// The read-only image holds only immutable system instructions. Prefix
// matching examines actual tokens, including control tokens, from index zero.
static unsigned restoreInstructions(const GPrompt *p,unsigned reuse){
    const uint32_t *it=(const uint32_t*)SEED_VA;
    const uint32_t *end=it+(64ULL<<18);
    if(it[0]!=0x3153464b||it[1]>8||it[2]!=KV_ROW||it[3]!=24)return reuse;
    unsigned count=it[1];it+=4;
    for(unsigned block=0;block<count;block++){
        if(it>=end)return reuse;
        unsigned n=*it++;
        if(!n||n>=G_CONTEXT||(uint64_t)n*(1+2*KV_ROW)>(uint64_t)(end-it))return reuse;
        if(n>reuse&&p->n>n){
            unsigned j=0;
            while(j<n&&p->ids[j]==it[j])j++;
            if(j==n){
                size_t bytes=(size_t)n*KV_ROW*sizeof(float);
                __builtin_memcpy(g->key,it+n,bytes);
                __builtin_memcpy(g->value,it+n+n*KV_ROW,bytes);
                return n;
            }
        }
        it+=n*(1+2*KV_ROW);
    }
    return reuse;
}
