// Linux display and input adapter. Open only the pre-reserved guest display
// resource as init, drop privileges, then launch Xvfb and Firefox as Kite.
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <signal.h>
#include <grp.h>
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include "bridge.h"
#include "limits.inc"
static unsigned pixelW,pixelH;
typedef void Display;
typedef unsigned long Window;
#define PROC(t,f,args) static t (*f)args
PROC(Display*,XOpenDisplay,(const char*));
PROC(Window,XDefaultRootWindow,(Display*));
PROC(int,XQueryTree,(Display*,Window,Window*,Window*,Window**,unsigned*));
PROC(int,XGetGeometry,(Display*,Window,Window*,int*,int*,unsigned*,unsigned*,unsigned*,unsigned*));
PROC(int,XGetWindowAttributes,(Display*,Window,void*));
PROC(int,XMoveResizeWindow,(Display*,Window,int,int,unsigned,unsigned));
PROC(int,XSetInputFocus,(Display*,Window,int,unsigned long));
PROC(int,XSetErrorHandler,(int(*)(Display*,void*)));
PROC(int,XFree,(void*));
PROC(int,XFlush,(Display*));
PROC(unsigned char,XKeysymToKeycode,(Display*,unsigned long));
PROC(int,XTestFakeKeyEvent,(Display*,unsigned,int,unsigned long));
PROC(int,XTestFakeButtonEvent,(Display*,unsigned,int,unsigned long));
PROC(int,XTestFakeMotionEvent,(Display*,int,int,int,unsigned long));
static Display *d;
static volatile FoxDisplay *bus;
#include "mapping.h"
#include "page.inc"
#include "transfer.inc"
static int ignore(Display *a,void *b){return 0;}
static void failure(const char *s){
    if(bus)bus->failed=1;
    fprintf(stderr,"Kite browser error: %s (%s)\n",s,strerror(errno));_exit(2);
}
static void run(const char *const argv[]){
    // Do not leave any control descriptor open in the browser.
    execv(argv[0],(char* const*)argv);perror(argv[0]);_exit(111);
}
static void loadX(void){
    void *x=dlopen("libX11.so.6",RTLD_NOW|RTLD_GLOBAL),*xt=dlopen("libXtst.so.6",RTLD_NOW);
    if(!x||!xt){fprintf(stderr,"%s\n",dlerror());failure("X libraries");}
#define GET(f) if(!(f=dlsym(x,#f)))failure(#f)
    GET(XOpenDisplay);GET(XDefaultRootWindow);GET(XQueryTree);GET(XGetGeometry);GET(XMoveResizeWindow);
    GET(XGetWindowAttributes);GET(XSetInputFocus);GET(XSetErrorHandler);GET(XFree);GET(XFlush);GET(XKeysymToKeycode);
#undef GET
#define GET(f) if(!(f=dlsym(xt,#f)))failure(#f)
    GET(XTestFakeKeyEvent);GET(XTestFakeButtonEvent);GET(XTestFakeMotionEvent);
#undef GET
}
static void key(unsigned long sym,int down){
    unsigned code=XKeysymToKeycode(d,sym);
    if(code)XTestFakeKeyEvent(d,code,down,0);
}
static void press(unsigned sym){key(sym,1);key(sym,0);}
static void typeKey(uint32_t v){
    static const char high[]="~!@#$%^&*()_+{}|:\"<>?",low[]="`1234567890-=[]\\;',./";
    int shift=0;
    if(v>=0x10000&&v<=0x100ff){key(0xffe3,1);press(v&255);key(0xffe3,0);return;}
    if(v>=0xff00&&v<=0xffff){press(v);return;}
    if(v<32||v>126)return;
    const char *p=strchr(high,(int)v);
    if(p){shift=1;v=low[p-high];}
    if(v>='A'&&v<='Z'){shift=1;v+=32;}
    if(shift)key(0xffe1,1);
    press(v);
    if(shift)key(0xffe1,0);
}
static void dispatchInput(void){
    for(unsigned n=0;n<FOX_RING;n++){
        uint32_t r=bus->read,w=__atomic_load_n(&bus->write,__ATOMIC_ACQUIRE);
        if(r==w)break;
        FoxEvent e=bus->events[r%FOX_RING];
        if(bus->target!=bus->visible||bus->slot!=bus->readySlot){
            if(e.type!=FOX_GOTO&&e.type!=FOX_EXTRACT)break;
        }
        if((e.type==FOX_CLICK||e.type==FOX_MOTION||e.type==FOX_PRESS||e.type==FOX_RELEASE)&&e.value<pixelW&&e.other<pixelH){
            XTestFakeMotionEvent(d,0,e.value,e.other,0);
            if(e.type==FOX_PRESS||e.type==FOX_RELEASE)XTestFakeButtonEvent(d,1,e.type==FOX_PRESS,0);
            if(e.type==FOX_CLICK){XTestFakeButtonEvent(d,1,1,0);XTestFakeButtonEvent(d,1,0,0);}
        }else if(e.type==FOX_KEY)typeKey(e.value);
        else if(e.type==FOX_GOTO)__atomic_store_n(&bus->navigate,e.value,__ATOMIC_RELEASE);
        else if(e.type==FOX_EXTRACT)__atomic_store_n(&bus->query,e.value,__ATOMIC_RELEASE);
        else if(e.type==FOX_WHEEL){unsigned code=e.value?4:5;XTestFakeButtonEvent(d,code,1,0);XTestFakeButtonEvent(d,code,0,0);}
        else if(e.type==FOX_BACK||e.type==FOX_FORWARD){key(0xffe9,1);press(e.type==FOX_BACK?0xff51:0xff53);key(0xffe9,0);}
        __atomic_store_n(&bus->read,r+1,__ATOMIC_RELEASE);
    }
    XFlush(d);
}
static int focus(void){
    Window root=XDefaultRootWindow(d),parent,back,*list=0,best=0;
    unsigned count=0;
    if(!XQueryTree(d,root,&back,&parent,&list,&count))return 0;
    for(unsigned j=0;j<count;j++){
        unsigned w,h,b,z;int x,y;
        if(XGetGeometry(d,list[j],&back,&x,&y,&w,&h,&b,&z)&&w>pixelW/2&&h>pixelH/2)best=list[j];
    }
    if(list)XFree(list);
    if(!best)return 0;
    XMoveResizeWindow(d,best,0,0,pixelW,pixelH);
    XSetInputFocus(d,best,2,0);XFlush(d);return 1;
}
int main(void){
    setbuf(stdout,NULL);setbuf(stderr,NULL);
    int fd=open("/dev/mem",O_RDWR|O_SYNC|O_CLOEXEC);
    if(fd<0)failure("reserved display device");
    void *base=mmap(NULL,FOX_WINDOW,PROT_READ|PROT_WRITE,MAP_SHARED,fd,FOX_OFFSET);
    close(fd);if(base==MAP_FAILED)failure("map display");
    bus=base;
    if(bus->magic!=FOX_STAMP)failure("missing Kite display");
    bus->state=1;bus->net=getenv("KITE_NET")!=NULL;
    if(setgroups(0,NULL)||setgid(1000)||setuid(1000)||getuid()==0)failure("user");
    puts("Kite browser / reserved display mapped, uid 1000");
    if(chdir("/home/kite"))failure("home");
    pid_t fetch=fork();if(fetch<0)failure("fork transfer");
    if(!fetch){restrictPorts(3);transfers();_exit(1);}
    while(!bus->target)usleep(50000);
    pixelW=bus->width;pixelH=bus->height;
    unsigned scale=bus->scale;
    if(pixelW<400||pixelH<240||pixelW>8192||pixelH>4096||(uint64_t)pixelW*pixelH>FOX_CAPACITY||
       (scale!=1&&scale!=2))failure("display geometry");
    char geometry[48],width[12],height[12];
    snprintf(geometry,sizeof geometry,"%ux%ux24",pixelW,pixelH);
    snprintf(width,sizeof width,"%u",pixelW);
    snprintf(height,sizeof height,"%u",pixelH);
    // Match CSS pixels to the native interface pixel ratio. Xvfb's software
    // pointer must never be captured into the shared framebuffer.
    FILE *prefs=fopen("profile/user.js","a");
    if(!prefs)failure("profile");
    fprintf(prefs,"\nuser_pref(\"layout.css.devPixelsPerPx\",\"%u.0\");\n",scale);
    if(fclose(prefs))failure("profile write");
    pid_t xpid=fork();if(xpid<0)failure("fork Xvfb");
    if(!xpid){restrictPorts(0);run((const char*[]) {"/usr/bin/Xvfb",":1","-screen","0",geometry,"-nocursor","-nolisten","tcp","-fbdir","/run/user/1000","-noreset",NULL});}
    loadX();
    for(int i=0;i<250&&!d;i++){usleep(100000);d=XOpenDisplay(NULL);}
    if(!d)failure("open X11 display");
    XSetErrorHandler(ignore);bus->state=2;
    int f=open("/run/user/1000/Xvfb_screen0",O_RDONLY|O_CLOEXEC);
    struct stat st;if(f<0||fstat(f,&st))failure("Xvfb pixels");
    uint32_t *fb=mmap(NULL,st.st_size,PROT_READ,MAP_SHARED,f,0);close(f);
    if(fb==MAP_FAILED||st.st_size<100)failure("Xvfb map");
    size_t offset=ntohl(fb[0])+12ULL*ntohl(fb[19]);
    if(ntohl(fb[4])!=pixelW||ntohl(fb[5])!=pixelH||ntohl(fb[12])!=pixelW*4||
       st.st_size<offset+pixelH*pixelW*4){fprintf(stderr,"%zu %ld %u\n",offset,st.st_size,ntohl(fb[12]));failure("image size");}
    uint8_t *pixels=(uint8_t*)fb+offset;
    printf("Kite browser / X11 ready, %dx%d\n",pixelW,pixelH);
    pid_t browser=fork();if(browser<0)failure("fork Firefox");
    if(!browser){restrictPorts(1);run((const char*[]) {"/usr/lib/firefox-esr/firefox-esr","--kiosk","--marionette","--no-remote","--new-instance","--profile","/home/kite/profile","--width",width,"--height",height,"file:///welcome.html",NULL});}
    pid_t helper=fork();if(helper<0)failure("fork page");
    if(!helper){restrictPorts(2);pageReader();_exit(1);}
    restrictPorts(0);
    unsigned passes=0,first=0;
    for(;;){
        int status;
        if(waitpid(browser,&status,WNOHANG)>0||waitpid(xpid,&status,WNOHANG)>0){
            fprintf(stderr,"Kite browser / child exit %d\n",status);failure("window closed");
        }
        bus->heartbeat++;
        if(!first&&!(passes%5)&&focus()){first=passes+1;puts("Kite browser / Firefox window ready");bus->state=3;}
        if(first){
            if(passes>=first+10)dispatchInput();
            if(passes==first+10)focus();
            {
                paintFrame(pixels,pixelW*pixelH);
            }
        }
        passes++;usleep(33000);
    }
}
