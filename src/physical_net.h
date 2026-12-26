// Host side of the network device. DMA descriptors only name kernel-owned
// bounce buffers. Never copy a Linux descriptor address to the device.
#include "netbus.h"
// Use single, non-writeback instructions so every MMIO trap has a
// valid instruction syndrome even with nested virtualisation enabled.
static inline U readPort(N addr){
    U v; __asm__ volatile("ldr %w0,[%1]":"=r"(v):"r"(addr):"memory");return v;
}
static inline void writePort(N addr,U v){
    __asm__ volatile("str %w0,[%1]"::"r"(v),"r"(addr):"memory");
}
static struct {
    Queue rx,tx;
    Byte rxbuf[QUEUE][PACKET_CAP],txbuf[QUEUE][PACKET_CAP];
    U busy[QUEUE],available;
} nic;
static void portQueue(Queue *q,N base,U port){
    writePort(base+0x30,port);
    U size=readPort(base+0x34);
    if(size<QUEUE||readPort(base+0x44))halt("Invalid virtual network queue");
    q->port=base;q->n=QUEUE;q->avail.flags=1;
    writePort(base+0x38,QUEUE);
    dmaAddr(base+0x80,(N)q->desc);dmaAddr(base+0x90,(N)&q->avail);dmaAddr(base+0xa0,(N)&q->used);
    fence();writePort(base+0x44,1);q->present=1;
}
static void networkDevice(void){
    for(N base=0xa000000;base<0xa004000;base+=512){
        if(readPort(base)!=0x74726976||readPort(base+4)!=2||readPort(base+8)!=1)continue;
        writePort(base+0x70,0);sync();
        if(readPort(base+0x70))return;
        writePort(base+0x70,1);writePort(base+0x70,3);
        writePort(base+0x14,1);
        if(!(readPort(base+0x10)&1))return;
        writePort(base+0x24,1);writePort(base+0x20,1);
        writePort(base+0x24,0);writePort(base+0x20,0);
        writePort(base+0x70,11);
        if(!(readPort(base+0x70)&8))return;
        portQueue(&nic.rx,base,0);portQueue(&nic.tx,base,1);
        each(i,QUEUE){
            nic.rx.desc[i]=(Desc){(N)nic.rxbuf[i],PACKET_CAP,2,0};
            postBuffer(&nic.rx,i);
        }
        writePort(base+0x70,15);fence();kick(&nic.rx);
        nic.available=1;trace("Kite / virtual network device present");return;
    }
}
static int sendPacket(const Byte *bytes,U size){
    U id,len;
    while(takeBuffer(&nic.tx,&id,&len))nic.busy[id]=0;
    each(i,QUEUE)if(!nic.busy[i]){
        memcpy(nic.txbuf[i],bytes,size);nic.busy[i]=1;
        nic.tx.desc[i]=(Desc){(N)nic.txbuf[i],size,0,0};
        postBuffer(&nic.tx,i);writePort(nic.tx.port+0x50,1);return 1;
    }
    return 0;
}
