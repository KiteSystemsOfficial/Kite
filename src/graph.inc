// One submission per transformer layer. Only the numerical data required
// by this operation is staged. Results remain provisional until completion.
_Static_assert(KG_INPUT + G_BATCH*KG_VECTOR<=KG_ROTARY,"activation capacity");
_Static_assert(KG_ROTARY+G_BATCH*512*4<=KG_OUTPUT,"rotation capacity");
_Static_assert(KG_OUTPUT+G_BATCH*FF*4<=KG_UP && KG_UP+G_BATCH*FF*4<=KG_X,"feed forward capacity");
_Static_assert(KG_X+G_BATCH*D*4<=KG_SIDE && KG_SIDE+G_BATCH*P*4<=KG_KEYS,"residual capacity");
_Static_assert(KG_KEYS+G_CONTEXT*1024*4<=KG_VALUES && KG_VALUES+G_CONTEXT*1024*4<=KG_RENDER,"KV capacity");
static int layerOnDevice(unsigned layer){
    if(!deviceReady)return 0;
    const unsigned b=g->batch,at=g->at,d=layer%6==5?512:256;
    if(!b||b>G_BATCH||at>G_CONTEXT-b||layer>=LAYERS)return 0;
    KGQueue *q=(void*)KG_AI_VA;
    float *x=(void*)(KG_AI_VA+KG_X),*side=(void*)(KG_AI_VA+KG_SIDE);
    float *rot=(void*)(KG_AI_VA+KG_ROTARY);
    float *k=(void*)(KG_AI_VA+KG_KEYS),*v=(void*)(KG_AI_VA+KG_VALUES);
    unsigned source=layer<24?layer:(d==512?23:22);
    unsigned offset=(source/6)*3584+(source%6)*512;
    unsigned rows=at+(layer>=24?b:0);
    // The same sin/cos coefficients are used by every head of a given size.
    // Store only the rotated portion of the head.
    for(unsigned i=0;i<b;i++){
        float pair[512]={0};
        for(unsigned j=0;j<d/2;j++)pair[j]=1;
        rotate_heads(pair,d,at+i);
        __builtin_memcpy(rot+i*d,pair,d*4);
        __builtin_memcpy(side+i*P,g->ple[i]+layer*P,P*4);
    }
    __builtin_memcpy(x,g->x,D*b*4);
    for(unsigned i=0;i<rows;i++){
        __builtin_memcpy(k+i*2*d,g->key[i]+offset,2*d*4);
        __builtin_memcpy(v+i*2*d,g->value[i]+offset,2*d*4);
    }
    q->op=KG_LAYER;q->cols=d;q->offset=layer;q->rows=at;q->batch=b;
    if(!kgWait(q)){deviceReady=0;return 0;}
    if(layer<24)for(unsigned i=at;i<at+b;i++){
        __builtin_memcpy(g->key[i]+offset,k+i*2*d,2*d*4);
        __builtin_memcpy(g->value[i]+offset,v+i*2*d,2*d*4);
    }
    __builtin_memcpy(g->x,x,D*b*4);
    return 1;
}
