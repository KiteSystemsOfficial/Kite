// Four-level, 4 KiB stage 1 tables. EL0 never receives the low kernel or MMIO
// mappings. Only the profile is common to the desktop and filesystem.
#include "arm.h"
#define XN (1ULL<<54)
#define PXN (1ULL<<53)
#define USR (1ULL<<6)
#define RO (1ULL<<7)
#define DEVICE (1ULL<<2)
#define RW (PXN|XN|USR)
#define RX (PXN|RO|USR)
#define PAGE 4096ULL
#define BLOCK (2*MIB)
#define MASK 0x0000fffffffff000ULL
typedef struct {
    N x[31],sp,pc,flags,fpcr,fpsr;
    N simd[64];
    N *root;
} Context;
_Static_assert(offsetof(Context,root)==800,"assembly context mismatch");
extern int resume(Context *);
extern Byte text_end[],ro_end[],ui_image[],ui_initial[],ui_end[],fs_image[],fs_initial[],fs_end[],worker_image[],worker_end[];
static N tables[224][512] __attribute__((aligned(4096)));
static U usedTables;
static N *nextTable(void){
    if(usedTables>=224)halt("No page tables left");
    return tables[usedTables++];
}
static N *descend(N *table,U index){
    N v=table[index];
    if(!v)table[index]=v=(N)nextTable()|3;
    if((v&3)!=3)halt("Overlapping translations");
    return (N*)(v&MASK);
}
static void map(N *root,N va,N pa,N bytes,N bits){
    if(((va|pa)&4095)||!bytes)halt("Invalid mapping");
    N end=va+bytes;
    while(va<end){
        N *p=descend(root,(va>>39)&511);
        p=descend(p,(va>>30)&511);
        int large=end-va>=BLOCK&&!((va|pa)&(BLOCK-1));
        N *entry=&p[(va>>21)&511];
        if(!large)entry=descend(p,(va>>21)&511)+((va>>12)&511);
        if(*entry)halt("Duplicate mapping");
        *entry=pa|bits|0x700|(large?1:3);
        pa+=large?BLOCK:PAGE;va+=large?BLOCK:PAGE;
    }
}
static N *kernelRoot;
static N allocNext=0x42000000;
static Byte *allocate(N bytes){
    N p=allocNext;
    allocNext+=(bytes+BLOCK-1)&~(BLOCK-1);
    if(allocNext>DISPLAY)halt("Domain RAM budget exceeded");
    return (Byte*)p;
}
static void activate(N *root){
    __asm__ volatile("dsb ishst; msr ttbr0_el1,%0; isb; tlbi vmalle1; dsb ish; isb"::"r"(root):"memory");
}
static void setupMMU(void){
    N *root=kernelRoot=nextTable();
    map(root,0x08000000,0x08000000,36*MIB,PXN|XN|DEVICE);
    map(root,BIOS_BASE,BIOS_BASE,(N)text_end-BIOS_BASE,RO|XN);
    map(root,(N)text_end,(N)text_end,ro_end-text_end,RO|XN|PXN);
    map(root,(N)ro_end,(N)ro_end,MEM_END-(N)ro_end,PXN|XN);
    WR(mair_el1,0x04ff); // normal WB, device nGnRE
    WR(tcr_el1,(2ULL<<32)|(1ULL<<23)|0x3510);
    activate(root);
    WR(sctlr_el1,0x30d01805);sync();
}
static void context(Context *c,N pc,N sp){
    memset(c,0,sizeof *c);c->root=nextTable();c->root[0]=kernelRoot[0];
    c->pc=pc;c->sp=sp;c->flags=0x340;
}
static Context ui,fs,ai;
static DesktopBus *desk;
static StorageBus *store;
static Exchange *call;
static void application(Context *c,const Byte *start,const Byte *data,const Byte *end,Byte *profile,Byte *bus,N busBytes){
    N rx=data-start,rw=end-data;
    if(!rx||rx>4*MIB||rx%PAGE||rw>12*MIB)halt("Invalid EL0 image");
    context(c,UI_BASE,UI_STACK);
    Byte *w=allocate(12*MIB);
    memcpy(w,data,rw);
    map(c->root,UI_BASE,(N)start,rx,RX);
    map(c->root,UI_BASE+rx,(N)w,12*MIB,RW);
    map(c->root,UI_STACK-MIB,(N)allocate(MIB),MIB,RW);
    map(c->root,UI_DISK,(N)profile,sizeof(Disk),RW);
    map(c->root,UI_CALL,(N)bus,busBytes,RW);
}
static void domains(void){
    Byte *profile=allocate(sizeof(Disk));
    desk=(void*)allocate(sizeof *desk);store=(void*)allocate(sizeof *store);
    application(&ui,ui_image,ui_initial,ui_end,profile,(Byte*)desk,sizeof *desk);
    application(&fs,fs_image,fs_initial,fs_end,profile,(Byte*)store,sizeof *store);
    map(fs.root,SCRATCH,(N)allocate(21*MIB),21*MIB,RW);
    if(wifiPort){
        map(ui.root,KW_UI,KW_PHYS,PAGE,RW);
        // The optional device owns only the second PL011. UART0 is the
        // console. Never put network names or sign-in bytes on the console.
        map(ui.root,KW_TX,KW_UART,PAGE,RW|DEVICE);
        desk->wifiPort=1;
        trace("Kite / wireless control page ready");
    }
    map(ui.root,UI_FRAME,accelerated?KG_PHYS+KG_VIDEO:DISPLAY,WIDTH*HEIGHT*4ULL,RW);
    context(&ai,CODE_VA,STACK_END);
    map(ai.root,CODE_VA,(N)worker_image,worker_end-worker_image,RX);
    map(ai.root,DATA_VA,(N)allocate(CALL_VA-DATA_VA),CALL_VA-DATA_VA,RW);
    call=(void*)allocate(sizeof *call);
    map(ai.root,CALL_VA,(N)call,sizeof *call,RW);
    map(ai.root,STACK_END-256*1024,(N)allocate(256*1024),256*1024,RW);
    Byte *stacks=allocate(512*1024);
    for(U i=0;i<4;i++)map(ai.root,STACK_END+i*0x20000+PAGE,(N)stacks+i*0x20000,0x20000-PAGE,RW);
    map(ai.root,ARENA_VA,(N)allocate(G_RAM_MB*MIB),G_RAM_MB*MIB,RW);
    if(accelerated){
        desk->gpu=1;
        // Only numerical tensors in the AI address space. Only the display
        // command and staging pixels in the desktop address space.
        map(ai.root,KG_AI_VA,KG_PHYS,KG_RENDER,RW);
        map(ui.root,KG_UI_VA,KG_PHYS+KG_RENDER,PAGE,RW);
        map(ui.root,KG_UI_VA+2*MIB,KG_PHYS+KG_PIXELS,KG_BYTES-KG_PIXELS,RW);
    }
    map(ai.root,SEED_VA,SEED_PHYS,64*MIB,RW|RO);
    N whole=GEMMA_SIZE&~(BLOCK-1);
    map(ai.root,MODEL_VA,MODEL_PHYS,whole,RW|RO);
    map(ai.root,MODEL_VA+whole,MODEL_PHYS+whole,GEMMA_SIZE-whole,RW|RO);
}
// UI_FOX starts on a 2 MiB boundary. Invalidate before reusing any mapping.
static void browserWindow(N pa){
    N *l2=descend(descend(ui.root,UI_FOX>>39),(UI_FOX>>30)&511);
    for(N i=0;i<FOX_WINDOW;i+=BLOCK)l2[((UI_FOX+i)>>21)&511]=0;
    activate(kernelRoot);
    if(pa)map(ui.root,UI_FOX,pa,FOX_WINDOW,RW);
}
