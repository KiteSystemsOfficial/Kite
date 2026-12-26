#include "arm.h"
#include "core/kite.h"
#include "core/strings.h"
#include "security/desktop.h"
#include "security/storage.h"
#include "browser/bridge.h"
#include "mmu.h"
#include "timer.h"
#include "virt.h"
#include "physical_net.h"
#include "virtual_net.h"
#include "hyp.h"
#include "relay.h"
#include "compute.h"
#include "services.h"

void fatal(N esr,N pc,N addr){
    print("EL1 fault ");hex(esr);hex(pc);hex(addr);halt("stopped");
}
void supervisor(void){
    trace("Kite / ARM64 reset at EL2, kernel at EL1");
    setupMMU();timerInit(0);
    trace("Kite / private translations and timer ready");
    videoInit();devices();domains();isolationTests();
    startHyp();filterInit();networkDevice();startCompute();
    desk->width=desk->pitch=WIDTH;desk->height=HEIGHT;desk->bgr=1;
    desk->model=1;desk->vm=1;desk->testBrowser=0;
    desk->size=volumeSectors;desk->x=mx;desk->y=my;
    if(!storage(FS_MOUNT))halt("Cannot start KFS");
    for(;;){
        desk->mounted=mounted;desk->bad=badDisk;desk->locked=locked;
        desk->encrypted=encrypted;desk->running=active;desk->jobs=jobs;
        desk->hasNet=nic.available;desk->pausedNet=networkOff;
        desk->browserNet=net.online;
        desk->now=milliseconds();
        if(!enter(&ui,12000,0)){
            serviceBrowser(1);halt("Desktop stopped");
        }
        dispatchUI();
    }
}
