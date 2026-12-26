#include "gpu.h"
_Static_assert(sizeof(Activation)==KG_VECTOR,"GPU input stride");
static int deviceReady;
static int onDevice(const Rows *r){
    if(!deviceReady)return 0;
    unsigned kind=r->act?KG_Q4:r->batch?KG_F16:KG_Q6;
    unsigned cols=r->width,count=r->rows,batch=r->batch?r->batch:1;
    // Very small tiles are usually cheaper to finish locally.
    if(kind==KG_Q4&&(uint64_t)cols*count*batch<1900000)return 0;
    KGQueue *q=(void*)KG_AI_VA;
    q->op=kind;q->offset=r->matrix-weights;
    q->cols=cols;q->rows=count;q->batch=batch;
    unsigned char *in=(void*)(KG_AI_VA+KG_INPUT);
    if(r->act){
        for(unsigned j=0;j<batch;j++){
            Activation *v=(void*)(in+KG_VECTOR*j);
            __builtin_memcpy(v->x,r->act[j].x,cols*2);
            __builtin_memcpy(v->scale,r->act[j].scale,cols/8);
        }
    }else __builtin_memcpy(in,r->input,cols*4);
    if(!kgWait(q)){deviceReady=0;return 0;}
    float *out=(float*)(KG_AI_VA+KG_OUTPUT);
    for(unsigned j=0;j<batch;j++)
        __builtin_memcpy(r->dst+j*r->stride,out+j*count,count*4);
    return 1;
}
static void clearDevice(void){
    if(deviceReady)__builtin_memset((void*)(KG_AI_VA+KG_INPUT),0,KG_RENDER-KG_INPUT);
}
