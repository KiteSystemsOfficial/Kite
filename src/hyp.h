// A single virtual CPU at EL1, time-sliced by Kite at EL2. Guest physical
// addresses are translated through an independent table. No passthrough.
#include "guest.h"
#define VM_BASE MEM_END
#define IPA_BASE 0x40000000ULL
#define VM_SIZE (1536*MIB)
#define GUEST_DT 0x47e00000ULL
#define IMAGE_SRC 0x280000000ULL
#define INITRD_SRC (IMAGE_SRC+64*MIB)
#define HCR_HOST (1ULL<<31)
#define HCR_GUEST (HCR_HOST|1|8|16|32|(1u<<13)|(1u<<14)|(1u<<19))
extern const Byte guestDT[],guestDTend[];
typedef struct {N x[31],pc,flags,fpcr,fpsr,reserved,simd[64];} Trap;
_Static_assert(sizeof(Trap)==800,"EL2 trap frame");
#define SYSTEM_REGS(m) m(sp_el0) m(sp_el1) m(elr_el1) m(spsr_el1) m(sctlr_el1) m(cpacr_el1) \
 m(vbar_el1) m(ttbr0_el1) m(ttbr1_el1) m(tcr_el1) m(mair_el1) m(amair_el1) m(far_el1) \
 m(esr_el1) m(cntkctl_el1) m(cntv_cval_el0) m(cntv_ctl_el0) m(tpidr_el0) m(tpidrro_el0) \
 m(tpidr_el1) m(contextidr_el1) m(par_el1) m(csselr_el1) m(mdscr_el1) m(afsr0_el1) m(afsr1_el1)
#define FIELD(r) N r;
typedef struct {Trap regs;SYSTEM_REGS(FIELD)} Vcpu;
static Vcpu host,linuxVM;
static N s2top[512] __attribute__((aligned(4096)));
static N s2leaf[2][512] __attribute__((aligned(4096)));
static U inGuest,configured;
static struct {U enabled[2],pending[2],active,pmr,cpu,dist,serial[16];} vgic;
static void saveCPU(Vcpu *c,Trap *frame){
    memcpy(&c->regs,frame,sizeof *frame);
#define SAVE(r) c->r=RD(r);
    SYSTEM_REGS(SAVE)
#undef SAVE
    WR(cntv_ctl_el0,0);sync();
}
static void loadCPU(const Vcpu *c,Trap *frame){
#define LOAD(r) WR(r,c->r);
    SYSTEM_REGS(LOAD)
#undef LOAD
    memcpy(frame,&c->regs,sizeof *frame);sync();
}
static U pendingIRQ(void){
    if(!vgic.cpu||!vgic.dist||!vgic.pmr||vgic.active)return 1023;
    U p=vgic.enabled[0]&vgic.pending[0];
    if(p)return __builtin_ctz(p);
    p=vgic.enabled[1]&vgic.pending[1];
    return p?32+__builtin_ctz(p):1023;
}
// Feed the virtual CPU interface through a software-backed list register.
// On nested hosts HCR.VI alone can leave the virtual timer pending after
// Linux returns from masked WFI. GICC_IAR and EOI remain emulated by Kite.
static void inject(void){
    if((RD(cntv_ctl_el0)&7)==5)vgic.pending[0]|=1u<<27;
    else vgic.pending[0]&=~(1u<<27);
    if(net.online&&net.irq)vgic.pending[1]|=1u<<4;
    U line=pendingIRQ();
    WR(ich_lr0_el2,line<1020?((1ULL<<62)|(1ULL<<60)|(0x80ULL<<48)|line):0);
    WR(hcr_el2,HCR_GUEST|(line<1020?128:0));
    sync();
}
static U gicReadWrite(U addr,int wr,U val){
    U offset=addr&4095;
    if(addr>=0x8010000){
        if(offset==0){if(wr)vgic.cpu=val&1;return vgic.cpu;}
        if(offset==4){if(wr)vgic.pmr=val&255;return vgic.pmr;}
        if(offset==12||offset==24){
            U irq=pendingIRQ();
            if(irq<64&&offset==12){
                vgic.pending[irq>>5]&=~(1u<<(irq&31));
                vgic.active=irq+1;
            }
            return irq;
        }
        if(offset==16&&wr&&(val&1023)+1==vgic.active)vgic.active=0;
        if(offset==252)return 0x0202043b;
        return 0;
    }
    if(!offset){if(wr)vgic.dist=val&1;return vgic.dist;}
    if(offset==4)return 1; // 64 virtual lines, one processor
    if(offset==8)return 0x0200143b;
    if(offset==0xfe8)return 0x20;
    if(offset>=0x800&&offset<0xc00)return 0x01010101;
    U word=(offset>>2)&1;
    if((offset&127)<8)switch(offset&~127){
        case 0x100:if(wr)vgic.enabled[word]|=val;return vgic.enabled[word];
        case 0x180:if(wr)vgic.enabled[word]&=~val;return vgic.enabled[word];
        case 0x200:if(wr)vgic.pending[word]|=val;return vgic.pending[word];
        case 0x280:if(wr)vgic.pending[word]&=~val;return vgic.pending[word];
    }
    if(offset==0xf00&&wr)vgic.pending[0]|=1u<<(val&15);
    return 0;
}
static U peripheral(U addr,int wr,U v){
    U off=addr&4095;
    if(off>=0xfe0){
        static const Byte amba[]={0x11,0x10,0x14,0,0x0d,0xf0,5,0xb1};
        if(addr>=0x9010000&&off==0xfe0)return 0x31;
        return amba[(off-0xfe0)>>2];
    }
    if(addr>=0x9010000)return off==0?MMIO(0x9010000):off==12;
    if(!off&&wr){
#ifdef KITE_GUEST_LOG
        if((v&255)>=32||(v&255)==10)MMIO(0x09000000)=v&255;
#endif
        return 0;
    }
    if(off==0x18)return 0x90;
    if(off<64){
        if(wr)vgic.serial[off>>2]=v;
        return vgic.serial[off>>2];
    }
    return 0;
}
static int emulateIO(Trap *r,N syndrome){
    if(!(syndrome&(1<<24)))return 0;
    N ipa=((RD(hpfar_el2)&0xfffffffff0ULL)<<8)|(RD(far_el2)&4095);
    U reg=(syndrome>>16)&31,wr=syndrome&64;
    U v=reg==31?0:r->x[reg];
    if((ipa>=0x8000000&&ipa<0x8001000)||(ipa>=0x8010000&&ipa<0x8012000))
        v=gicReadWrite(ipa,wr,v);
    else if((ipa>=0x9000000&&ipa<0x9001000)||(ipa>=0x9010000&&ipa<0x9011000))
        v=peripheral(ipa,wr,v);
    else if(ipa>=0xa000000&&ipa<0xa000200)
        v=netRegister(ipa-0xa000000,wr,v);
    else return 0;
    if(!wr&&reg!=31)r->x[reg]=v;
    r->pc+=4;return 1;
}
static void stageTwo(void){
    for(N i=0;i<VM_SIZE/BLOCK;i++){
        N ipa=IPA_BASE+i*BLOCK;
        s2top[ipa>>30]=(N)s2leaf[(ipa>>30)-1]|3;
        s2leaf[(ipa>>30)-1][(ipa>>21)&511]=(VM_BASE+i*BLOCK)|0x7fd;
    }
    WR(vtcr_el2,(1u<<31)|(2<<16)|0x3559);
    WR(vttbr_el2,(1ULL<<48)|(N)s2top);
    __asm__ volatile("dsb ishst; isb; tlbi vmalls12e1is; dsb ish; isb":::"memory");
    WR(vttbr_el2,0);sync();
}
static void resetGuest(void){
    memset(&linuxVM,0,sizeof linuxVM);
    memset(&vgic,0,sizeof vgic);
    linuxVM.regs.pc=IPA_BASE+2*MIB;
    linuxVM.regs.x[0]=GUEST_DT;
    linuxVM.regs.flags=0x3c5;
    linuxVM.sctlr_el1=0x30d00800;
    linuxVM.cpacr_el1=3<<20;
    linuxVM.tcr_el1=0x80803510;
    vgic.enabled[0]=0xffff;
    stageTwo();configured=1;
}
static void runGuest(Trap *r){
    saveCPU(&host,r);inGuest=1;
    WR(cnthctl_el2,1);
    WR(vmpidr_el2,0x80000000u);WR(vpidr_el2,RD(midr_el1));
    WR(vttbr_el2,(1ULL<<48)|(N)s2top);
    WR(hcr_el2,HCR_GUEST);sync();
    WR(ich_vmcr_el2,0xff000002u);
    WR(ich_hcr_el2,1);
    WR(cnthp_tval_el2,RD(cntfrq_el0)/200);
    WR(cnthp_ctl_el2,1);
    loadCPU(&linuxVM,r);inject();
}
static void backToKite(Trap *r,int result){
    WR(cnthp_ctl_el2,0);sync();
    WR(ich_hcr_el2,0);
    WR(ich_lr0_el2,0);sync();
    saveCPU(&linuxVM,r);
    WR(hcr_el2,HCR_HOST);WR(cnthctl_el2,3);sync();
    WR(vttbr_el2,0);sync();
    loadCPU(&host,r);inGuest=0;r->x[0]=result;
    if(!result)configured=0;
}
void hypFatal(N reason,N pc,N far){
    print("EL2 fault ");hex(reason);hex(pc);hex(far);halt("stopped");
}
extern N start_worker(N id);
void hypExit(Trap *r,N irq){
    N reason=RD(esr_el2);
    U ec=reason>>26;
    if(!inGuest){
        if(irq||ec!=0x16||(reason&65535)!=75||(r->flags&15)!=5)hypFatal(reason,r->pc,RD(far_el2));
        switch(r->x[0]){
        case 4:case 5:case 6:case 7:case 8:r->x[0]=start_worker(r->x[0]-3);return;
        case 1:resetGuest();r->x[0]=1;return;
        case 2:if(configured){runGuest(r);return;}break;
        case 3:configured=0;memset(&linuxVM,0,sizeof linuxVM);break;
        }
        r->x[0]=0;return;
    }
    if(irq){
        WR(cnthp_ctl_el2,0);sync();
        N id=RD(icc_iar1_el1);
        if(id<1020){WR(icc_eoir1_el1,id);sync();}
        backToKite(r,1);return;
    }
    if(ec==0x01){r->pc+=4;backToKite(r,2);return;}
    if(ec==0x16||ec==0x17){
        if(ec==0x17)r->pc+=4;
        switch((U)r->x[0]){
        case 0x84000000:r->x[0]=2;break; // PSCI 0.2
        case 0x84000008:case 0x84000009:backToKite(r,0);return;
        default:r->x[0]=~0ULL;break;
        }
    }else if(ec!=0x24||!emulateIO(r,reason)){
        print("Kite / guest stopped ");hex(reason);hex(r->pc);hex(RD(far_el2));trace("");
        backToKite(r,0);return;
    }
    inject();
}
static N hypercall(N command){
    register N x asm("x0")=command;
    __asm__ volatile("hvc #75":"+r"(x)::"memory");
    return x;
}
static void startHyp(void){
    map(kernelRoot,IMAGE_SRC,IMAGE_SRC,256*MIB,RO|PXN|XN);
    map(kernelRoot,VM_BASE,VM_BASE,VM_SIZE,PXN|XN);
    activate(kernelRoot);
    MMIO(REDIST+0x10080)|=1u<<26;
    *(volatile Byte*)(REDIST+0x10400+26)=0x80;
    MMIO(REDIST+0x10100)=1u<<26;
    sync();trace("Kite / EL2 guest facility available");
}
static int prepareLinux(U online){
    if(MMIO(IMAGE_SRC+56)!=0x644d5241)return 0;
    Byte *dt=(Byte*)(VM_BASE+GUEST_DT-IPA_BASE);
    memcpy(dt,guestDT,guestDTend-guestDT);
    memset(&net,0,sizeof net);net.online=online&&nic.available;
    if(net.online)dt[DTB_NET]='1';
    if(!randomBlock(dt+DTB_SEED,64))return 0;
    memcpy((void*)(VM_BASE+2*MIB),(void*)IMAGE_SRC,IMAGE_SIZE);
    memcpy((void*)(VM_BASE+128*MIB),(void*)INITRD_SRC,INITRAMFS);
    __asm__ volatile("dsb sy; ic iallu; dsb sy; isb":::"memory");
    return hypercall(1);
}
static void vmInfo(DesktopBus *d){
    if(d->op==D_CAPS)d->status[0]=0;
    else set(d->status,"Kite controls the ARM64 virtual CPU. Open Browser to start Linux.");
}
