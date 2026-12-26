// Stateless egress policy in its own EL0 process. No mappings to devices,
// Linux memory, personal data, model weights or the desktop.
#include "netbus.h"
#define UI_CALL ((3ULL<<39)+(32ULL<<20))
typedef unsigned char B;
static unsigned half(const B *p){return p[0]*256u+p[1];}
static unsigned ip(const B *p){return (half(p)<<16)|half(p+2);}
static int publicAddress(unsigned a){
    unsigned b=a>>24;
    if(!b||b==10||b==127||b>=224)return 0;
    if((a>>22)==0x191||(a>>16)==0xa9fe||(a>>20)==0xac1||(a>>16)==0xc0a8||
       (a>>17)==0x6309)return 0;
    return (a>>8)!=0xc00000&&(a>>8)!=0xc00002&&(a>>8)!=0xc63364&&(a>>8)!=0xcb0071;
}
static int check(const Packet *p){
    // Twelve-byte virtio-net header. No offloads are negotiated.
    if(p->size<12+14||p->size>PACKET_CAP)return 0;
    const B *frame=p->bytes+12,*data=frame+14;
    unsigned n=p->size-26,kind=half(frame+12);
    if(p->out&&(p->bytes[0]||p->bytes[1]))return 0;
    const unsigned self=0x0a00020f,gw=0x0a000202,dns=0x0a000203;
    if(kind==0x806){
        if(n<28||ip(data)!=0x00010800u||half(data+4)!=0x0604||
           (half(data+6)!=1&&half(data+6)!=2))return 0;
        unsigned local=ip(data+(p->out?14:24)),peer=ip(data+(p->out?24:14));
        return local==self&&(peer==gw||peer==dns);
    }
    if(kind!=0x800||n<28||data[0]!=0x45||(half(data+6)&0xbfff))return 0;
    unsigned size=half(data+2);
    if(size>n||size<28)return 0;
    unsigned local=ip(data+(p->out?12:16)),remote=ip(data+(p->out?16:12));
    unsigned port=half(data+(p->out?22:20));
    if(local!=self)return 0;
    if(remote==dns)return port==53&&(data[9]==17||(data[9]==6&&size>=40));
    return publicAddress(remote)&&data[9]==6&&size>=40&&(port==80||port==443);
}
#ifndef HOST_TEST
extern void desktop_yield(void);
static volatile unsigned live=1;
void kite_main(void){
    Packet *p=(Packet*)UI_CALL;
    while(live){p->allowed=check(p);desktop_yield();}
}
#endif
