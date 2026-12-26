// Each service gets a copy of bounded arguments. Only the filesystem sees
// the block transport. Only Gemma sees the read-only weights.
static U mounted,badDisk,encrypted,locked,fsDead,aiDead;
static int storage(U op){
    if(fsDead)return 0;
    store->op=op;store->capacity=volumeSectors;store->refresh=!!desk->refresh;
    if(op==FS_CREATE||op==FS_OPEN){
        store->passLength=desk->passLength;
        memcpy(store->pass,desk->pass,sizeof store->pass);
        memset(desk->pass,0,sizeof desk->pass);desk->passLength=0;
        if(store->passLength>sizeof store->pass)goto fail;
    }
    for(U n=0;n<2048;n++){
        if(!enter(&fs,12000,0))break;
        if(store->op==FS_DONE){
            mounted=store->mounted;badDisk|=store->bad;
            encrypted=store->encrypted;locked=store->locked;
            desk->refresh=store->refresh;
            memset(store->buffer,0,sizeof store->buffer);
            return store->ok;
        }
        if(store->op==FS_TRACE){store->status[sizeof store->status-1]=0;trace(store->status);continue;}
        if(store->op==FS_RANDOM){store->ok=randomBlock(store->buffer,store->count);continue;}
        if(store->op==FS_FLUSH){store->ok=storageIO(4,0,0,0);continue;}
        if(store->op!=FS_READ&&store->op!=FS_WRITE)break;
        U at=store->at,count=store->count;
        if(!at||!count||count>128||at>=16383||count>16383-at)break;
        int write=store->op==FS_WRITE;
        if(write&&(!mounted||badDisk||locked||op==FS_MOUNT))break;
        store->ok=storageIO(write,at,count,store->buffer);
    }
fail:
    fsDead=badDisk=1;mounted=0;
    memset(store,0,sizeof *store);
    trace("Kite / KFS unavailable, writes stopped");
    return 0;
}
static U inference,purgePending;
static void purgeModel(void);
static void engine(void){
    Exchange *x=&desk->modelCall;x->result=-1;
    if(aiDead||x->op<INIT||x->op>CANCEL||x->prompt.n>G_CONTEXT)return;
    each(i,x->prompt.n)if(x->prompt.ids[i]>=G_VOCAB)return;
    if(concurrent&&x->op==ADVANCE){
        if(!pollModel(x))aiDead=1;
        if(x->result<0||x->result==2)inference=0;
        return;
    }
    if(!drainModel()){aiDead=1;return;}
    memcpy(call,x,sizeof *x);
    call->input[sizeof call->input-1]=0;
    memset(call->reply,0,sizeof call->reply);
    if(!runModelStep()){
        aiDead=1;trace("Kite / stopped Gemma worker");
    }else{
        if(x->op==CANCEL)call->result=1;
        call->reply[sizeof call->reply-1]=0;
        memcpy(x,call,sizeof *x);
    }
    if(x->op==BEGIN)inference=x->result==1;
    if(x->op==CANCEL||(x->op==ADVANCE&&(x->result<0||x->result==2)))inference=0;
    memset(call,0,sizeof *call);
}
static void purgeModel(void){
    if(aiDead||!drainModel()){aiDead=1;return;}
    memset(call,0,sizeof *call);
    call->op=CANCEL;
    if(!runModelStep())aiDead=1;
    memset(call,0,sizeof *call);
    inference=purgePending=0;
    trace("Kite / context cache cleared");
}
static U active,jobs,session;
static volatile FoxDisplay *window;
static U shown,reading;
static void openBrowser(void){
    if(active)return;
    if(!prepareLinux(!networkOff)){set(desk->error,"Linux could not initialise.");return;}
    window=(volatile FoxDisplay*)(VM_BASE+FOX_OFFSET);
    browserWindow(VM_BASE+FOX_OFFSET);
    memset((void*)window,0,sizeof *window);
    window->magic=FOX_STAMP;window->session=++session;
    window->request=net.online?1:2;
    desk->error[0]=0;active=3;jobs++;shown=reading=0;
    trace("Kite / ARM64 Firefox session requested");
    trace(net.online?"Kite / filtered virtual network enabled":"Kite / guest network absent");
}
static int serviceBrowser(U stop){
    if(!active)return 0;
    if(!stop&&!window->failed){
        serviceNetwork();
        N status=hypercall(2);
        if(!shown&&window->paint){shown=1;trace("Kite / first Firefox frame");}
        if(!reading&&window->reader){reading=1;trace("Kite / Firefox reader attached");}
        if(status==2){
            timerSet(1);__asm__ volatile("wfi");timerOff();
        }
        if(status)return 0;
    }
    window->request=0;
    net.online=0;hypercall(3);
    browserWindow(0);window=0;active=0;
    memset((void*)VM_BASE,0,VM_SIZE);
    if(accelerated)memset((void*)(KG_PHYS+KG_PIXELS),0,KG_BYTES-KG_PIXELS);
    trace("Kite / guest memory cleared");
    set(desk->error,stop?"Select Browser to reopen Firefox.":"Firefox stopped. Select Browser to try again.");
    set(desk->status,stop?"Stopped Firefox and its Linux session.":desk->error);
    return 1;
}
static void dispatchUI(void){
    DesktopBus *d=desk;
    d->result=0;
    if(purgePending&&!inference)purgeModel();
    switch(d->op){
    case D_NEXT:
        d->result=input();d->x=mx;d->y=my;d->ctrl=ctrl;
        d->seen=mouseSeen;d->moved=mouseMoved;mouseMoved=0;break;
    case D_IDLE:idle();break;
    case D_COMMIT:if(d->refresh)purgePending=1;
        if(mounted&&!locked&&!badDisk)d->result=storage(FS_COMMIT);break;
    case D_UNLOCK:d->result=storage(FS_OPEN);break;
    case D_LOCK:purgeModel();memset(&desk->modelCall,0,sizeof desk->modelCall);d->result=storage(FS_LOCK);break;
    case D_CREATE:d->result=storage(FS_CREATE);break;
    case D_RTC:d->result=rtc(d->arg);break;
    case D_ENGINE:engine();break;
    case D_TRACE:
        d->status[sizeof d->status-1]=0;
        if(!find(d->status,"\n")&&!find(d->status,"\r"))trace(d->status);
        break;
    case D_CHECK:break; // Link and policy flags are refreshed on every return.
    case D_CAPS:case D_CPU:case D_LINUX:vmInfo(d);break;
    case D_NETWORK:
        if(nic.available&&d->arg<=1&&(!active||net.online||d->arg)){
            networkOff=d->arg;
            d->result=1;
            trace(networkOff?"Kite / internet paused":"Kite / internet allowed");
        }
        break;
    case D_FOX:openBrowser();break;
    case D_SERVICE:case D_STOP:d->result=serviceBrowser(d->op==D_STOP);break;
    default:halt("Unknown desktop request");
    }
}
