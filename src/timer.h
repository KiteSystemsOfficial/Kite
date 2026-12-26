// Non-secure group 1, per CPU. Use the physical timer for both preemption
// and bounded sleep, leaving the virtual timer for a Linux guest.
#define REDIST 0x080a0000
#define DIST 0x08000000
static void timerInit(U cpu){
    WR(cntkctl_el1,2); // EL0 reads only the virtual counter for GPU deadlines.
    N redist=REDIST+cpu*0x20000;
    MMIO(redist+0x14)&=~2u;
    for(U i=0;MMIO(redist+0x14)&4;i++)if(i>1000000)halt("Redistributor unavailable");
    if(!cpu)MMIO(DIST)=0x12;
    MMIO(redist+0x10080)|=(1u<<30);
    *(volatile Byte*)(redist+0x10400+30)=0x80;
    MMIO(redist+0x10100)=1u<<30;
    WR(icc_pmr_el1,0xff);WR(icc_igrpen1_el1,1);
    sync();
}
static void timerSet(U ms){
    WR(cntp_tval_el0,RD(cntfrq_el0)*ms/1000);
    WR(cntp_ctl_el0,1);sync();
}
static void timerOff(void){
    WR(cntp_ctl_el0,0);sync();
    N id=RD(icc_iar1_el1);
    if(id<1020){WR(icc_eoir1_el1,id);sync();}
}
static void idle(void){
    timerSet(8);
    __asm__ volatile("wfi");
    timerOff();
}
static int enter(Context *c,U timeout,int probe){
    activate(c->root);
    timerSet(timeout);
    int irq=resume(c);
    N cause=RD(esr_el1),far=RD(far_el1);
    timerOff();activate(kernelRoot);
    if(probe){
        N expected=c->root==ai.root?UI_BASE:CALL_VA;
        if(!irq&&(cause>>26)==0x24&&far==expected&&(cause&60)==4)return 1;
        print("Unexpected probe ");hex(cause);hex(far);hex(c->pc);trace("");return 0;
    }
    if(irq||(cause>>26)!=0x15||(cause&0xffff)){
        print("EL0 stopped ");hex(cause);hex(c->pc);hex(far);
        trace(irq?"deadline":"fault");return 0;
    }
    return 1;
}
static void isolationTests(void){
    Context a=ui,b=fs,m=ai;
    a.pc=b.pc=UI_BASE+64;
    call->op=VERIFY_RIGHTS;
    if(!enter(&a,200,1)||!enter(&b,200,1)||!enter(&m,200,1))
        halt("EL0 isolation check failed");
    memset(call,0,sizeof *call);
    trace("Kite / EL0 access probes passed for desktop, storage and Gemma");
}
