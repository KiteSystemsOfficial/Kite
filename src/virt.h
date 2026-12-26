#include "arm.h"
// QEMU virt fw_cfg. Directory entries and DMA descriptors use big endian.
#define CFG 0x09020000
static U configRead(U n){
    U result=0;
    while(n--)result=(result<<8)|*(volatile Byte*)CFG;
    return result;
}
static void videoInit(void){
    *(volatile S*)(CFG+8)=__builtin_bswap16(0x19);
    U count=configRead(4),sel=0;
    if(count>1024)halt("Invalid fw_cfg directory");
    for(U i=0;i<count;i++){
        U size=configRead(4),id=configRead(2);configRead(2);
        char name[57];
        for(U j=0;j<56;j++)name[j]=configRead(1);
        name[56]=0;
        if(eq(name,"etc/ramfb")&&size==28)sel=id;
        if(eq(name,"opt/kite/wireless-v2")&&size==1)wifiPort=1;
        if(eq(name,"opt/kite/accelerator-v2")&&size==1)accelerated=1;
    }
    if(!sel)halt("No ramfb descriptor");
    if(accelerated){
        map(kernelRoot,KG_PHYS,KG_PHYS,KG_BYTES,PXN|XN);
        activate(kernelRoot);
        if(MMIO(KG_PHYS)!=KG_ID||MMIO(KG_PHYS+KG_RENDER)!=KG_ID)accelerated=0;
        if(accelerated)trace("Kite / virtual GPU compute and graphics queues ready");
    }
    struct __attribute__((packed)) {N addr; U fmt,flags,w,h,pitch;} spec={
        __builtin_bswap64(accelerated?KG_PHYS+KG_VIDEO:DISPLAY),__builtin_bswap32(0x34325258),0,
        __builtin_bswap32(WIDTH),__builtin_bswap32(HEIGHT),__builtin_bswap32(WIDTH*4)};
    struct {volatile U control; U size; N addr;} req={
        __builtin_bswap32((sel<<16)|24),__builtin_bswap32(sizeof spec),__builtin_bswap64((N)&spec)};
    fence();
    *(volatile N*)(CFG+16)=__builtin_bswap64((N)&req);
    sync();
    N t=milliseconds();
    while(req.control)if(milliseconds()-t>500)halt("ramfb setup failed");
    trace("Kite / Inter display at 2560 x 1600");
}
static U rtc(U index){
    N secs=MMIO(0x9010000);
    if(index==11)return 6;
    if(index==0)return secs%60;
    if(index==2)return secs/60%60;
    if(index==4)return secs/3600%24;
    U days=secs/86400,y=1970,m=1;
    for(;;y++){
        U length=365+(!(y%4)&&(y%100||!(y%400)));
        if(days<length)break;
        days-=length;
    }
    static const U lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    for(;m<12;m++){
        U n=lengths[m-1]+(m==2&&!(y%4)&&(y%100||!(y%400)));
        if(days<n)break;
        days-=n;
    }
    return index==7?days+1:index==8?m:index==9?y%100:0;
}
enum { QUEUE=64 };
typedef struct {N addr;U len;S flags,next;} Desc;
typedef struct {S type,code;I value;} Input;
typedef struct {
    Desc desc[QUEUE] __attribute__((aligned(16)));
    struct {S flags;volatile S idx;S slot[QUEUE];S pad;} avail;
    struct {S flags;volatile S idx;struct {U id,len;} item[QUEUE];S pad;} used __attribute__((aligned(4)));
    Input input[QUEUE];
    N port;
    S n,last;
    U present;
} Queue;
static Queue inputs[2],block,rng;
static U nInput,volumeSectors;
static void postBuffer(Queue *q,S id){
    S index=q->avail.idx;
    q->avail.slot[index%q->n]=id;
    fence();q->avail.idx=index+1;fence();
}
static void kick(Queue *q){MMIO(q->port+0x50)=0;}
static int takeBuffer(Queue *q,U *id,U *len){
    if(!q->present||q->last==q->used.idx)return 0;
    fence();
    U at=q->last++%q->n;
    *id=q->used.item[at].id;*len=q->used.item[at].len;
    if(*id>=q->n){q->present=0;return 0;}
    MMIO(q->port+0x64)=3;
    return 1;
}
static int transact(Queue *q,U expected){
    if(!q->present)return 0;
    postBuffer(q,0);kick(q);
    N start=milliseconds();U id,n;
    while(!takeBuffer(q,&id,&n)){
        if(milliseconds()-start>3000||!q->present){
            q->present=0;MMIO(q->port+0x70)=0;trace("Kite / device timeout");return 0;
        }
    }
    return id==0&&n==expected;
}
static void dmaAddr(N reg,N addr){MMIO(reg)=addr;MMIO(reg+4)=addr>>32;}
static int device(Queue *q,N base,U id){
    MMIO(base+0x70)=0;
    sync();
    if(MMIO(base+0x70)!=0)return 0;
    MMIO(base+0x70)=1;MMIO(base+0x70)=3;
    MMIO(base+0x14)=1;
    if(!(MMIO(base+0x10)&1))return 0;
    MMIO(base+0x24)=1;MMIO(base+0x20)=1;
    MMIO(base+0x14)=0;U caps=MMIO(base+0x10);
    if(id==2&&((caps&32)||!(caps&512)))return 0;
    MMIO(base+0x24)=0;MMIO(base+0x20)=id==2?512:0;
    MMIO(base+0x70)=11;if(!(MMIO(base+0x70)&8))return 0;
    MMIO(base+0x30)=0;
    U size=MMIO(base+0x34);
    if(size<4||MMIO(base+0x44))return 0;
    q->n=size>QUEUE?QUEUE:size;q->port=base;q->avail.flags=1;
    MMIO(base+0x38)=q->n;
    dmaAddr(base+0x80,(N)q->desc);dmaAddr(base+0x90,(N)&q->avail);dmaAddr(base+0xa0,(N)&q->used);
    fence();MMIO(base+0x44)=1;MMIO(base+0x70)=15;
    q->present=1;
    if(id==18){
        each(i,q->n){q->desc[i]=(Desc){(N)&q->input[i],8,2,0};postBuffer(q,i);}
        kick(q);
    }
    return 1;
}
static Byte randomPool[64];
static int randomBlock(Byte *out,U n){
    if(!rng.present||n>64||!n)return 0;
    rng.desc[0]=(Desc){(N)randomPool,n,2,0};
    if(!transact(&rng,n))return 0;
    memcpy(out,randomPool,n);memset(randomPool,0,sizeof randomPool);return 1;
}
static struct {U op,reserved;N sector;Byte data[65536],status;} ioBlock;
static int storageIO(U op,U at,U count,void *out){
    if(!block.present||!volumeSectors||count>128||at>=volumeSectors||count>volumeSectors-at)return 0;
    U bytes=count<<9;
    ioBlock.op=op;ioBlock.sector=at;ioBlock.status=255;
    if(op==1)memcpy(ioBlock.data,out,bytes);
    block.desc[0]=(Desc){(N)&ioBlock,16,1,bytes?1:2};
    block.desc[1]=(Desc){(N)ioBlock.data,bytes,op?1:3,2};
    block.desc[2]=(Desc){(N)&ioBlock.status,1,2,0};
    if(!transact(&block,op==0?bytes+1:1)||ioBlock.status)return 0;
    if(op==0)memcpy(out,ioBlock.data,bytes);
    return 1;
}
static void devices(void){
    for(N base=0xa000000;base<0xa004000;base+=512){
        if(MMIO(base)!=0x74726976||MMIO(base+4)!=2)continue;
        U id=MMIO(base+8);
        if(id==18&&nInput<2){if(device(&inputs[nInput],base,id))nInput++;}
        if(id==4&&!rng.present)device(&rng,base,id);
        if(id==2&&!block.present&&device(&block,base,id)){
            U cap=MMIO(base+0x100);
            if(MMIO(base+0x104)||cap<16384||cap>=0x10000000)continue;
            volumeSectors=cap;
            char head[512];
            if(!storageIO(0,0,1,head)||!prefix(head,"Kite-Personal-03"))volumeSectors=0;
        }
    }
    if(nInput!=2||!rng.present)halt("Missing keyboard, tablet or entropy source");
    if(!volumeSectors)halt("Missing or unrecognised personal disk. No writes attempted.");
    trace("Kite / keyboard, tablet, entropy and personal volume ready");
}
enum {UP=128,DOWN,LEFT,RIGHT,PGUP,PGDN,HOMEKEY,ENDKEY,DELETEKEY,CLICK,RELEASE,WHEEL_UP,WHEEL_DOWN,F1=150};
static U shift,caps,ctrl,mouseSeen,mouseMoved,mx=640,my=400;
static int key(Input e){
    static const char lowerKeys[]="\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'\x60\0\\zxcvbnm,./\0*\0 ";
    static const char upperKeys[]="\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    U v=e.code;
    if(v==42||v==54){U mask=v==42?1:2;shift=e.value?shift|mask:shift&~mask;return 0;}
    if(v==29||v==97){ctrl=!!e.value;return 0;}
    if(v==272)return e.value?CLICK:RELEASE;
    if(!e.value)return 0;
    if(v==58){caps^=1;return 0;}
    if(v>=59&&v<=68)return F1+v-59;
    switch(v){
        case 96:return 13;case 98:return '/';case 102:return HOMEKEY;case 103:return UP;
        case 104:return PGUP;case 105:return LEFT;case 106:return RIGHT;case 107:return ENDKEY;
        case 108:return DOWN;case 109:return PGDN;case 111:return DELETEKEY;
    }
    if(v>=sizeof lowerKeys-1)return 0;
    U c=lowerKeys[v];
    if(ctrl&&alpha(c))return lower(c)-96;
    return (!!shift^(caps&&alpha(c)))?upperKeys[v]:c;
}
static int input(void){
    each(k,nInput){
        Queue *q=inputs+k;U id,bytes;
        for(U j=0;j<QUEUE&&takeBuffer(q,&id,&bytes);j++){
            Input e=q->input[id];
            postBuffer(q,id);kick(q);
            if(bytes!=8)continue;
            if(e.type==3&&e.code<=1&&e.value>=0&&e.value<32768){
                if(e.code)my=(U)e.value*800/32768;else mx=(U)e.value*1280/32768;
                mouseMoved=mouseSeen=1;
            }
            if(e.type==2&&e.code==8&&e.value)return e.value>0?WHEEL_UP:WHEEL_DOWN;
            if(e.type==1){int value=key(e);if(value)return value;}
        }
    }
    return 0;
}
