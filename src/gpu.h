#pragma once
#include <stdint.h>
// Fixed-size, little-endian numeric queues. No device pointers, filenames,
// model-supplied sizes, strings or guest instructions are accepted by the host.
#define KG_PHYS 0x2c0000000ULL
#define KG_M (1u<<20)
#define KG_BYTES (44u*KG_M)
#define KG_COMPUTE 0
#define KG_INPUT (16u<<10)
#define KG_OUTPUT KG_M
// Only this layer's floating-point inputs and outputs cross the queue.
// The full attention cache, tokenizer and model control stay in Kite.
#define KG_ROTARY (768u<<10)
#define KG_KEYS (4u*KG_M)
#define KG_VALUES (6u*KG_M)
#define KG_UP (2304u<<10)
#define KG_X (3584u<<10)
#define KG_SIDE (3904u<<10)
#define KG_RENDER (8u*KG_M)
#define KG_VIDEO (10u*KG_M)
#define KG_PIXELS (26u*KG_M)
#define KG_ID 0x4b475031u
#define KG_AI_VA (CODE_VA+(96ULL<<20))
#define KG_UI_VA (UI_BASE+(160ULL<<20))
#define KG_COPY 4
#define KG_FILL 5
#define KG_Q4 1
#define KG_F16 2
#define KG_Q6 3
#define KG_VECTOR 21760
#define KG_LAYER 6
typedef struct {
    uint32_t magic,submitted,completed,success;
    uint32_t op,cols,rows,batch;
    uint64_t offset;
    uint32_t x,y,w,h,colour,prepare,discard;
} KGQueue;
#if defined(KITE_ARM_FAST)
static inline unsigned kgWait(KGQueue *q){
    unsigned id=__atomic_load_n(&q->submitted,__ATOMIC_RELAXED)+1;
    __atomic_store_n(&q->submitted,id,__ATOMIC_RELEASE);
    // The EL0 counter is enabled by the supervisor. A stopped host device
    // must never leave the worker or UI spinning indefinitely.
    uint64_t freq,now;
    __asm__ volatile("mrs %0,cntfrq_el0":"=r"(freq));
    __asm__ volatile("mrs %0,cntvct_el0":"=r"(now));
    uint64_t end=now+freq*2;
    while(__atomic_load_n(&q->completed,__ATOMIC_ACQUIRE)!=id){
        for(unsigned j=0;j<128;j++)__asm__ volatile("nop");
        __asm__ volatile("mrs %0,cntvct_el0":"=r"(now));
        if(now>=end){
            // A late completion is never consumed. The host clears its
            // scratch area as soon as the outstanding command retires.
            if(q->op!=KG_FILL&&q->op!=KG_COPY)__atomic_store_n(&q->discard,1,__ATOMIC_RELEASE);
            return 0;
        }
    }
    return q->success;
}
#endif
