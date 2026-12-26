// The guest owns layout and text. Use the 2D queue for large solid areas
// and for Firefox's XRGB surfaces. Keep the small controls on the CPU.
#include "gpu.h"
static int gpuDisplay;
static int renderRectangle(U x,U y,U w,U h,U rgb,const volatile U *src,U sw,U sh){
    if(!gpuDisplay||!w||!h||x>=2560||y>=1600||w>2560-x||h>1600-y)return 0;
    KGQueue *q=(KGQueue*)KG_UI_VA;
    q->op=src?KG_COPY:KG_FILL;
    q->x=x;q->y=y;q->w=w;q->h=h;q->colour=rgb;q->cols=sw;q->rows=sh;
    if(src){
        N bytes=(N)sw*sh*4;
        if(sw<2||sh<2||sw>4096||sh>4096||bytes>KG_BYTES-KG_PIXELS)return 0;
        // Linux is paused until the UI hands time back to the hypervisor.
        // Expose only the displayed pixel array, never the browser mailbox.
        __builtin_memcpy((void*)(KG_UI_VA+(2ULL<<20)),(const void*)src,bytes);
    }
    if(kgWait(q))return 1;
    gpuDisplay=0;
    return 0;
}
