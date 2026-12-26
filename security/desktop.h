#pragma once
#include "worker.h"
#define UI_BASE (3ULL<<39)
#define UI_STACK (UI_BASE+(20ULL<<20))
#define UI_CALL (UI_BASE+(32ULL<<20))
#define UI_DISK (UI_BASE+(40ULL<<20))
#define UI_FOX (UI_BASE+(64ULL<<20))
#define UI_FRAME (UI_BASE+(128ULL<<20))
enum { D_NEXT=1,D_IDLE,D_COMMIT,D_TRACE,D_RTC,D_ENGINE,D_CAPS,D_CPU,D_LINUX,D_FOX,D_SERVICE,D_STOP,
       D_CHECK,D_CLOCK,D_START,D_VAULT,D_UNLOCK,D_LOCK,D_CREATE,D_NETWORK };
typedef struct {
    U op,arg,result;
    U width,height,pitch,bgr,vm,testBrowser,model,frameOffset;
    U size,mounted,bad,jobs,running,seen,moved,ctrl,refresh;
    int x,y;
    N now;
    char status[512],error[192];
    // Preserve the existing ARM64 desktop IPC offsets.
    N reserved[10];
    U reserved32;
    U encrypted,locked,passLength;
    Byte pass[96];
    Exchange modelCall;
    U gpu;
    // Provided by the ARM supervisor. No SSIDs or sign-in data on this bus.
    U wifiPort,hasNet,pausedNet,browserNet;
} DesktopBus;
_Static_assert(sizeof(DesktopBus)<=16384,"desktop IPC size");
