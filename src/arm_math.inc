// Runs in the EL0 Gemma address space. Each CPU takes a range of rows,
// retaining the reduction order within a row and using no per-task allocation.
typedef struct {
    const uint8_t *matrix;
    const Activation *act;
    float *dst;
    const float *input;
    unsigned width,stride,rows,batch;
} Rows;
static struct {
    unsigned readers;
    unsigned next __attribute__((aligned(64)));
    Rows job __attribute__((aligned(64)));
} team;
#define PUBLISHED (1U<<31)
typedef __fp16 Half4 __attribute__((vector_size(8),aligned(2),may_alias));
typedef float Float4 __attribute__((vector_size(16),aligned(4),may_alias));
static inline float halfDot(const uint16_t *a,const float *x,unsigned n){
    F4 sum={0};
    for(unsigned j=0;j<n;j+=4)
        sum+=*(const Float4*)(x+j)*__builtin_convertvector(*(const Half4*)(a+j),F4);
    return sum4(sum);
}
// Fuse Q6_K decompression and reduction. Keep the same four independent
// partial sums and avoid materialising 10 KiB for every vocabulary entry.
static inline float scoreRow(const uint8_t *w,const float *x){
    typedef int8_t S16 __attribute__((vector_size(16)));
    F4 sum={0};
    for(unsigned tile=0;tile<G_WIDTH/256;tile++,w+=210){
        float mult=f16(w+208);
        for(unsigned j=0;j<16;j++,x+=16){
            B16 lo=*(const B16*)(w+(j/8)*64+(j%4)*16);
            B16 hi=*(const B16*)(w+128+(j/8)*32+(j%2)*16);
            B16 code=((lo>>((j&4)?4:0))&15)|(((hi>>(j&6))&3)<<4);
            S16 s=(S16)(code-32);
            float scale=mult*(int8_t)w[192+j];
#define ADD4(k) sum+=*(const Float4*)(x+k)*(__builtin_convertvector(__builtin_shufflevector(s,s,k,k+1,k+2,k+3),F4)*scale)
            ADD4(0);ADD4(4);ADD4(8);ADD4(12);
#undef ADD4
        }
    }
    return sum4(sum);
}
// Unroll the common four-input tile. Sharing unpacked weights between
// several input tokens reduces rereads of the model during prompt evaluation.
static inline void tile(const Rows *t,unsigned row,unsigned count,unsigned first,unsigned cols){
    unsigned blocks=t->width/32;
    const uint8_t *w=t->matrix+(size_t)row*blocks*18;
    const Activation *q=t->act+first;
    for(unsigned i=0;i<count;i++){
        F4 sum[4]={{0}};
        for(unsigned j=0;j<blocks;j++,w+=18){
            float scale=f16(w);
            B8 l=*(const B8*)(w+2),r=*(const B8*)(w+10);
            I8 a=unpack_lo(l),b=unpack_lo(r),c=unpack_hi(l),d=unpack_hi(r);
            for(unsigned h=0;h<cols;h++){
                float m=scale*q[h].scale[j];
                sum[h]+=dot32(a,b,c,d,q[h].x+j*4)*m;
            }
        }
        for(unsigned h=0;h<cols;h++)t->dst[(first+h)*t->stride+row+i]=sum4(sum[h]);
    }
}
static void calculate(const Rows *t,unsigned start,unsigned n){
    if(t->act){
        unsigned h=0;
        for(;h+4<=t->batch;h+=4)tile(t,start,n,h,4);
        for(;h<t->batch;h++)tile(t,start,n,h,1);
    }else if(!t->batch){
        for(unsigned i=start;i<start+n;i++)
            t->dst[i]=scoreRow(t->matrix+(size_t)i*(G_WIDTH/256*210),t->input);
    }else{
        const uint16_t *base=(const uint16_t*)t->matrix;
        for(unsigned i=start;i<start+n;i++)t->dst[i]=halfDot(base+(size_t)i*G_WIDTH,t->input,G_WIDTH);
    }
}
static void runRows(void){
    const Rows *t=&team.job;
    unsigned grain=t->rows>=2048?32:8;
    for(;;){
        unsigned i=__atomic_fetch_add(&team.next,grain,__ATOMIC_RELAXED);
        if(i>=t->rows)return;
        calculate(t,i,t->rows-i<grain?t->rows-i:grain);
    }
}
static void arm_assist(void){
    // Bound idle spinning. A late participant must take a reference before
    // reading any fields. The publisher always participates, even on one CPU.
    for(unsigned i=0,jobs=0;i<30000&&jobs<24;i++){
        unsigned v=__atomic_load_n(&team.readers,__ATOMIC_RELAXED);
        if(!(v&PUBLISHED)||__atomic_load_n(&team.next,__ATOMIC_RELAXED)>=10240)continue;
        if(!__atomic_compare_exchange_n(&team.readers,&v,v+1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))continue;
        runRows();
        __atomic_fetch_sub(&team.readers,1,__ATOMIC_RELEASE);
        jobs++;
        // A new admission is useful only after the next row counter resets.
        unsigned before=__atomic_load_n(&team.next,__ATOMIC_RELAXED);
        while(i<30000&&__atomic_load_n(&team.next,__ATOMIC_RELAXED)>=before)i++;
    }
}
#include "gpumath.inc"
static void parallel(Rows t){
    if(t.batch&&onDevice(&t))return;
    team.job=t;
    __atomic_store_n(&team.next,0,__ATOMIC_RELAXED);
    __atomic_store_n(&team.readers,PUBLISHED,__ATOMIC_RELEASE);
    runRows();
    // Closing admission before waiting makes this safe even when an
    // assistant was preempted between checking availability and joining.
    __atomic_fetch_and(&team.readers,~PUBLISHED,__ATOMIC_ACQ_REL);
    while(__atomic_load_n(&team.readers,__ATOMIC_ACQUIRE))__asm__ volatile("nop");
}
static void linear(const uint8_t *w,float *y,unsigned stride,const Activation *q,
                   unsigned n,unsigned rows,unsigned batch){
    parallel((Rows){w,q,y,0,n,stride,rows,batch});
}
