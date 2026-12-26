// Linked independently. No kernel symbols, system calls or device handles.
#include "worker.h"
#include "../ai/gemma/gemma.c"
void *memcpy(void *a,const void *b,size_t n){
    for(size_t i=0;i<n;i++)((unsigned char*)a)[i]=((const unsigned char*)b)[i];return a;
}
void *memset(void *a,int c,size_t n){
    for(size_t i=0;i<n;i++)((unsigned char*)a)[i]=c;return a;
}
__attribute__((noreturn,section(".entry"))) void enter(
    unsigned assistant,unsigned acceleration
){
    if(!assistant&&((Exchange*)CALL_VA)->op==INIT)deviceReady=acceleration;
    if(assistant){arm_assist();__asm__ volatile("svc #0" ::: "memory");__builtin_unreachable();}
    Exchange *x=(Exchange*)CALL_VA;
    switch(x->op){
    case PROBE:x->result=1;break;
    case VERIFY_RIGHTS:x->result=*(volatile unsigned*)(3ULL<<39);break;
    case INIT:x->result=gemma_init((void*)MODEL_VA,GEMMA_SIZE,(void*)ARENA_VA,G_RAM_MB<<20);break;
    case TEXT:x->result=gemma_text(&x->prompt,x->input);break;
    case TURN:x->result=gemma_turn(&x->prompt,x->role,x->hasText?x->input:0);break;
    case BEGIN:x->result=gemma_begin(&x->prompt);break;
    case ADVANCE:{
        x->result=gemma_advance(&x->progress);
        if(x->result<0||x->result==2)clearDevice();
        const char *s=gemma_result();
        for(unsigned i=0;i<sizeof x->reply-1&&s[i];i++)x->reply[i]=s[i];
        break;
    }
    case CANCEL:gemma_cancel();break;
    }
    __asm__ volatile("svc #0" ::: "memory");
    __builtin_unreachable();
}
