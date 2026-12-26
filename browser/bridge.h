#pragma once
#include <stdint.h>
#define FOX_RAM_MB 1536u
// Kite addresses the shared display relative to the VM's RAM base.
// The guest maps it at the corresponding absolute physical address.
#ifdef KITE_USER
#define FOX_OFFSET (736ULL<<20)
#else
#define FOX_OFFSET (1760ULL<<20)
#endif
#define FOX_WINDOW (48ULL<<20)
#define FOX_TEST_BASE (9ULL<<30)
#define FOX_TABS 3
#define FOX_CAPACITY 6200000u
#define FOX_WIDTH 1152
#define FOX_HEIGHT 620
#define FOX_STAMP 0x4b464f58u
#define FOX_RING 512u
enum { FOX_MOTION=1,FOX_CLICK,FOX_KEY,FOX_GOTO,FOX_WHEEL,FOX_BACK,FOX_FORWARD, FOX_EXTRACT, FOX_PRESS, FOX_RELEASE };
typedef struct { uint32_t type,value,other; } FoxEvent;
typedef struct {
    uint32_t magic,request,session,state;
    uint32_t write,read,paint,page;
    uint32_t heartbeat,net,failed,query,reply,reader,navigate,loaded;
    char address[1024];
    FoxEvent events[FOX_RING];
    uint32_t pixels[2][FOX_CAPACITY];
    char text[32768];
    // Browser metadata and file transfers are bounded, never host pointers.
    uint32_t target,visible,mode,insert,inserted,inputResult;
    char url[1024],link[1024],compose[1025];
    uint32_t job,done,status,size;
    char fetch[1024];
    unsigned char bytes[32769];
    // Physical pixels. The kernel retains its own checked copy of the geometry.
    uint32_t width,height,scale;
    uint32_t slot,readySlot,navSlot,readSlot,locationSeq,locationSlot;
    char liveURL[1024],liveTitle[160];
    uint32_t recipientSeq;
    char recipient[240],expected[240];
} FoxDisplay;
_Static_assert(sizeof(FoxDisplay)<=FOX_WINDOW,"frame size");
