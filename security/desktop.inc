#include "../kernel/platform.h"
#include "desktop.h"
#include "graphics.inc"
#include "../kernel/raster.h"
#include "../core/kite.c"
#include "../kernel/inspect.h"
#include "../browser/bridge.h"
#include "desktop.h"
enum { UP=128, DOWN, LEFT, RIGHT, PGUP, PGDN, HOMEKEY, ENDKEY, DELETEKEY, CLICK, RELEASE, WHEEL_UP, WHEEL_DOWN, F1=150 };
static Platform io;
static I mx,my;
static U ctrl,mouseMoved,mouseSeen,volumeSectors,mounted,badDisk,running,jobCount,foxLastFrame,foxLastState,foxLastReader;
static const U irqOK=1,paged=1,poolBase=1;
static volatile FoxDisplay *fox;
static char foxError[192],report[512];
static DesktopBus *const desk=(DesktopBus*)UI_CALL;
extern void desktop_yield(void);
static U request(U op){
    desk->op=op;desktop_yield();
    mounted=desk->mounted;badDisk=desk->bad;running=desk->running;jobCount=desk->jobs;
    fox=running==3?(volatile FoxDisplay*)UI_FOX:0;
    return desk->result;
}
static void desktopSetup(void){
    gpuDisplay=desk->gpu;
    io.width=desk->width;io.height=desk->height;io.pitch=desk->pitch;io.bgr=desk->bgr;
    io.fb=(U*)(UI_FRAME+desk->frameOffset);io.vm=desk->vm;io.testBrowser=desk->testBrowser;
    io.gemmaStatus=desk->model;volumeSectors=desk->size;
    mounted=desk->mounted;badDisk=desk->bad;mx=desk->x;my=desk->y;
}
static N milliseconds(void){return desk->now;}
static int readKey(void){
    U k=request(D_NEXT);mx=desk->x;my=desk->y;mouseMoved|=desk->moved;
    mouseSeen=desk->seen;ctrl=desk->ctrl;return k;
}
static void idleCPU(void){request(D_IDLE);}
static U lastCommitted;
static void commitDisk(void){
    if(!mounted||(!refreshCopies&&lastCommitted==disk.generation))return;
    desk->refresh=refreshCopies;request(D_COMMIT);refreshCopies=desk->refresh;
    if(mounted)lastCommitted=disk.generation;
}
static void trace(const char *s){set(desk->status,s);request(D_TRACE);}
static int service(int stop){
    int res=request(stop?D_STOP:D_SERVICE);
    if(res){set(report,desk->status);set(foxError,desk->error);}return res;
}
static const char *guestCapability(void){request(D_CAPS);return *desk->status?desk->status:0;}
static const char *guestCpuTest(void){request(D_CPU);return desk->status;}
static const char *launch64(void){request(D_LINUX);return desk->status;}
static void enterBrowser(void){
    if(running!=3)foxLastFrame=foxLastState=foxLastReader=0;
    request(D_FOX);set(foxError,desk->error);
}
static int foxEvent(U type,U value,U other){
    if(!fox)return 0;U i=fox->write;
    if(i-__atomic_load_n(&fox->read,__ATOMIC_ACQUIRE)>=FOX_RING)return 0;
    fox->events[i%FOX_RING]=(FoxEvent){type,value,other};
    __atomic_store_n(&fox->write,i+1,__ATOMIC_RELEASE);return 1;
}
#define E4B_BASE 0
static Exchange *const ipc=&((DesktopBus*)UI_CALL)->modelCall;
static int model(U op){
    ipc->op=op;request(D_ENGINE);return ipc->result;
}
int gemma_init(const void *data,N bytes,void *arena,size_t space){return model(INIT)==1;}
static int encode(GPrompt *p,U role,const char *s,U op){
    if(p->n>G_CONTEXT||(s&&len(s)>=sizeof ipc->input))return 0;
    clear(ipc,sizeof *ipc);ipc->prompt=*p;ipc->role=role;ipc->hasText=!!s;
    if(s)set(ipc->input,s);
    if(model(op)!=1)return 0;*p=ipc->prompt;return 1;
}
int gemma_turn(GPrompt *p,U role,const char *s){return encode(p,role,s,TURN);}
int gemma_text(GPrompt *p,const char *s){return s&&encode(p,0,s,TEXT);}
int gemma_begin(const GPrompt *p){clear(ipc,sizeof *ipc);ipc->prompt=*p;return model(BEGIN)==1;}
int gemma_advance(GProgress *p){int r=model(ADVANCE);*p=ipc->progress;return r;}
const char *gemma_result(void){return ipc->reply;}
void gemma_cancel(void){model(CANCEL);clear(ipc,sizeof *ipc);}
void *memcpy(void *,const void *,size_t);
void *memset(void *,int,size_t);
