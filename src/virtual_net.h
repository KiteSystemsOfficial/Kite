// MMIO state for the Linux-side NIC. Only word-sized configuration is
// accepted here. Queue contents are processed after returning to Kite.
typedef struct {N desc,avail,used;U n,on;S next,done;} Ring;
static struct { U online,sel,features,driver,irq,status;Ring ring[2];} net;
static U netRegister(U off,U write,U value){
    if(!net.online)return 0;
    if(!write){
        static const Byte mac[6]={0x52,0x54,0,0x12,0x34,0x56};
        if(off>=256&&off<262)return mac[off-256];
        switch(off){
        case 0:return 0x74726976;
        case 4:return 2;
        case 8:return 1;
        case 12:return 0x4554494b;
        case 16:return net.features==0?32:net.features==1;
        case 0x34:return net.sel<2?QUEUE:0;
        case 0x44:return net.sel<2?net.ring[net.sel].on:0;
        case 0x60:return net.irq;
        case 0x70:return net.status;
        default:return 0;
        }
    }
    switch(off){
    case 0x14:net.features=value;break;
    case 0x24:net.driver=value;break;
    case 0x30:net.sel=value;break;
    case 0x64:net.irq&=~value;break;
    case 0x70:
        if(!value){memset(&net,0,sizeof net);net.online=1;}
        else net.status=value;
        break;
    default:
        if(net.sel>=2)return 0;
        Ring *r=net.ring+net.sel;
        if(off==0x44){r->on=value==1;return 0;}
        if(r->on)return 0;
        if(off==0x38){r->n=value;return 0;}
        N *field=off/16==8?&r->desc:off/16==9?&r->avail:off/16==10?&r->used:0;
        if(field&&(off%16==0||off%16==4)){
            U shift=(off&4)?32:0;
            *field=(*field&~(0xffffffffULL<<shift))|((N)value<<shift);
        }
    }
    return 0;
}
