// CPU 0 owns the desktop and guest. CPU 1 can run only the unprivileged
// model worker with its own timer, exception frame and stage-one tables.
// One outstanding request. No queue of stale prompts after Stop or lock.
enum { FREE, RUNNING, FINISHED, FAILED };
static struct {
    U ready, state, stop;
    N progress;
} lane __attribute__((aligned(64)));
#define acquire(p) __atomic_load_n(&(p),__ATOMIC_ACQUIRE)
#define publish(p,v) __atomic_store_n(&(p),v,__ATOMIC_RELEASE)
static U concurrent;
static int runModelStep(void){
    ai.x[0]=0;ai.x[1]=accelerated;ai.sp=STACK_END;ai.pc=CODE_VA;ai.flags=0x340;
    return enter(&ai,15000,0);
}
static void rest(U ms){
    timerSet(ms);
    __asm__ volatile("wfi");
    timerOff();
}
static void assist(U cpu){
    Context c={0};c.root=ai.root;
    for(;;){
        if(acquire(lane.state)!=RUNNING){rest(6);continue;}
        c.sp=STACK_END+(cpu-1)*0x20000;c.pc=CODE_VA;c.flags=0x340;c.x[0]=cpu;
        if(!enter(&c,15000,0))halt("Kite / assistant stopped");
    }
}
void secondary(U cpu){
    WR(mair_el1,0x04ff);
    WR(tcr_el1,(2ULL<<32)|(1ULL<<23)|0x3510);
    activate(kernelRoot);
    WR(sctlr_el1,0x30d01805);sync();
    timerInit(cpu);
    publish(lane.ready,cpu);
    if(cpu>1)assist(cpu);
    for(;;){
        if(acquire(lane.state)!=RUNNING){rest(8);continue;}
        int ok=1;
        // Avoid a round trip to the desktop on every layer of one token.
        while(!acquire(lane.stop)){
            if(!(ok=runModelStep()))break;
            GProgress p=call->progress;
            N packed=(p.layer&255)|((N)(p.consumed&65535)<<8)|((N)(p.total&65535)<<24);
            publish(lane.progress,packed);
            if(call->result!=0||call->op!=ADVANCE)break;
        }
        publish(lane.state,ok?FINISHED:FAILED);
    }
}
static void startCompute(void){
    sync();
    for(U cpu=1;cpu<=5;cpu++){
        if(hypercall(3+cpu)!=0)break;
        N limit=milliseconds()+800;
        while(acquire(lane.ready)<cpu&&milliseconds()<limit)rest(1);
        if(acquire(lane.ready)!=cpu)break;
        concurrent=cpu;
    }
    char count[2]={'1'+concurrent,0};
    print("Kite / active CPUs ");trace(count);
    trace(concurrent?"Kite / CPU 1 ready for background Gemma":"Kite / single CPU inference");
}
// The caller can only reuse the shared buffer once the worker has handed it back.
static int drainModel(void){
    if(!concurrent)return 1;
    publish(lane.stop,1);
    N end=milliseconds()+16000;
    while(acquire(lane.state)==RUNNING&&milliseconds()<end)rest(1);
    U state=acquire(lane.state);
    if(state==RUNNING||state==FAILED)return 0;
    publish(lane.state,FREE);
    publish(lane.progress,0);
    return 1;
}
static void queueAdvance(void){
    memset(call,0,sizeof *call);
    call->op=ADVANCE;
    publish(lane.stop,0);
    publish(lane.state,RUNNING);
}
static int pollModel(Exchange *x){
    U state=acquire(lane.state);
    if(state==FAILED)return 0;
    if(state==FINISHED){
        x->result=call->result;x->progress=call->progress;
        memcpy(x->reply,call->reply,sizeof x->reply);
        x->reply[sizeof x->reply-1]=0;
        // Start the next token while the desktop paints this one. Stop,
        // lock and a new prompt still drain this single outstanding job.
        if(x->result==1)queueAdvance();
        else publish(lane.state,FREE);
        return 1;
    }
    if(state==FREE)queueAdvance();
    else rest(2);
    N v=acquire(lane.progress);
    x->progress=(GProgress){v&255,(v>>8)&65535,(v>>24)&65535};
    x->result=0;
    return 1;
}
