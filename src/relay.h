static Context filter;
static Packet *packet;
extern const Byte net_image[],net_initial[],net_end[];
static void filterInit(void){
    packet=(Packet*)allocate(PAGE);
    context(&filter,UI_BASE,UI_STACK);
    Byte *w=allocate(PAGE);
    if(net_end-net_initial>PAGE)halt("Filter image too large");
    memcpy(w,net_initial,net_end-net_initial);
    map(filter.root,UI_BASE,(N)net_image,net_initial-net_image,RX);
    map(filter.root,UI_BASE+(net_initial-net_image),(N)w,PAGE,RW);
    map(filter.root,UI_CALL,(N)packet,PAGE,RW);
    map(filter.root,UI_STACK-PAGE,(N)allocate(PAGE),PAGE,RW);
    Context check=filter;check.pc=UI_BASE+64;
    if(!enter(&check,200,1))halt("Network worker isolation failed");
    trace("Kite / EL0 network filter isolated");
}
// Keep the display running while offline. Consume and discard descriptors
// at the boundary so queued requests cannot be replayed on reconnection.
static U networkOff;
static int allowed(int out,const Byte *bytes,U n){
    if(networkOff||!n||n>PACKET_CAP||!net.online)return 0;
    packet->out=out;packet->size=n;packet->allowed=0;
    memcpy(packet->bytes,bytes,n);
    if(!enter(&filter,200,0)){net.online=0;nic.available=0;return 0;}
    return !!packet->allowed;
}
static void *guestRange(N ipa,N size,U alignment){
    // Check both ends before adding the host RAM base. Never follow a
    // guest pointer while the virtual CPU is running.
    if((ipa&(alignment-1))||!size||size>VM_SIZE||ipa<IPA_BASE||ipa-IPA_BASE>VM_SIZE-size)return 0;
    return (void*)(VM_BASE+(ipa-IPA_BASE));
}
static int relayOne(U tx,Byte *buf,U size){
    Ring *r=&net.ring[tx];
    U n=r->n;
    if(!r->on||n<2||n>QUEUE||(n&(n-1)))return 0;
    Desc *desc=guestRange(r->desc,16*n,16);
    S *avail=guestRange(r->avail,6+2*n,2);
    S *used=guestRange(r->used,6+8*n,4);
    if(!desc||!avail||!used)return 0;
    S pending=avail[1]-r->next;
    if(!pending||pending>n)return 0;
    U first=avail[2+(r->next%n)],i=first,total=0;
    struct {Byte *p;U n;} spans[QUEUE];
    U parts=0,done=0;
    do{
        if(i>=n||parts>=n)return 0;
        Desc d=desc[i];
        if(d.flags&~3u||!!(d.flags&2)==tx||d.len>65536)return 0;
        Byte *p=guestRange(d.addr,d.len,1);
        if(!p)return 0;
        spans[parts].p=p;spans[parts++].n=d.len;
        total+=d.len;i=d.next;
        if(!(d.flags&1))break;
    }while(1);
    if(tx&&total<=PACKET_CAP){
        U at=0;
        each(j,parts){memcpy(buf+at,spans[j].p,spans[j].n);at+=spans[j].n;}
        if(allowed(1,buf,total)){
            memset(buf,0,12);
            if(!sendPacket(buf,total))return 0;
        }
    }else if(!tx&&total>=size){
        buf[10]=1;buf[11]=0;
        each(j,parts){
            U bytes=spans[j].n<size-done?spans[j].n:size-done;
            memcpy(spans[j].p,buf+done,bytes);done+=bytes;
            if(done==size)break;
        }
    }
    U *entry=(U*)(used+2)+(r->done%n)*2;
    entry[0]=first;entry[1]=done;
    fence();used[1]=++r->done;r->next++;net.irq=1;
    return 1;
}
static void serviceNetwork(void){
    if(!nic.available||!net.online||!(net.status&4))return;
    Byte bounce[PACKET_CAP];
    for(U i=0;i<32&&relayOne(1,bounce,0);i++){}
    U id,len;
    for(U i=0;i<32&&takeBuffer(&nic.rx,&id,&len);i++){
        if(allowed(0,nic.rxbuf[id],len))relayOne(0,nic.rxbuf[id],len);
        postBuffer(&nic.rx,id);kick(&nic.rx);
    }
}
