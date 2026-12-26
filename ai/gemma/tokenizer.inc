// Gemma's byte-pair ranks live in the GGUF. Only gemma_turn inserts
// control tokens. Text with a literal chat delimiter stays ordinary text.
enum { VOC_SLOTS=524288, MERGE_SLOTS=1048576, INVALID=0xffffffffu };
typedef struct { uint32_t a,b,id,rank; } Merge;
typedef struct {
    uint32_t offsets[G_VOCAB], vocab[VOC_SLOTS];
    Merge pairs[MERGE_SLOTS];
} Tokenizer;
static Tokenizer *tok;
static uint32_t tokenhash(const uint8_t *s,unsigned n){
    uint32_t h=2166136261u;
    while(n--)h=(h^*s++)*16777619;
    return h;
}
static const uint8_t *piece(unsigned id){return weights+tok->offsets[id];}
static unsigned length(const uint8_t *w){return w[-8]|(unsigned)w[-7]<<8;}
static unsigned lookup(const uint8_t *s,unsigned n){
    uint32_t h=tokenhash(s,n);
    for(;;h++){
        unsigned entry=tok->vocab[h&(VOC_SLOTS-1)];
        if(!entry)return INVALID;
        const uint8_t *w=piece(entry-1);
        if(length(w)==n){
            unsigned j=0;while(j<n&&w[j]==s[j])j++;
            if(j==n)return entry-1;
        }
    }
}
static Merge *pair_slot(unsigned a,unsigned b){
    uint32_t h=(a*0x9e3779b1u)^(b*0x85ebca77u);
    for(;;h++){
        Merge *p=tok->pairs+(h&(MERGE_SLOTS-1));
        if(!p->rank||(p->a==a&&p->b==b))return p;
    }
}
static int tokens_init(void){
    const uint8_t *ptr=weights+G_TOKENS;
    for(unsigned i=0;i<G_VOCAB;i++){
        ptr+=8;
        unsigned n=length(ptr),h=tokenhash(ptr,n)&(VOC_SLOTS-1);
        while(tok->vocab[h])h=(h+1)&(VOC_SLOTS-1);
        tok->vocab[h]=i+1;tok->offsets[i]=(unsigned)(ptr-weights);
        ptr+=n;
    }
    ptr=weights+G_MERGES;
    for(unsigned i=1;i<=514906;i++){
        ptr+=8;
        uint8_t t[144];
        unsigned n=length(ptr),k=0;
        if(n>=sizeof t)return 0;
        while(k<n&&ptr[k]!=' '){t[k]=ptr[k];k++;}
        if(k==0||k+1>=n)return 0;
        for(unsigned j=k+1;j<n;j++)t[j-1]=ptr[j];
        unsigned a=lookup(ptr,k),b=lookup(ptr+k+1,n-k-1),id=lookup(t,n-1);
        if(a==INVALID||b==INVALID||id==INVALID)return 0;
        Merge *m=pair_slot(a,b);
        if(!m->rank)*m=(Merge){a,b,id,i};
        ptr+=n;
    }
    return 1;
}
static int append_id(GPrompt *p,unsigned id){
    if(p->n>=G_CONTEXT||id>=G_VOCAB)return 0;
    p->ids[p->n++]=id;return 1;
}
int gemma_text(GPrompt *p,const char *s){
    if(!tok||!s||!p)return 0;
    unsigned ids[4096],n=0;
    for(const uint8_t *t=(const uint8_t*)s;*t;){
        if(n+4>=4096)return 0;
        unsigned size=1;
        if(*t>=192){
            unsigned need=*t<224?2:*t<240?3:4;
            while(size<need&&(t[size]&192)==128)size++;
        }
        unsigned v=*t==' '?236743:lookup(t,size);
        if(v==INVALID||v<105){
            for(unsigned i=0;i<size;i++)ids[n++]=238+t[i];
        }else ids[n++]=v;
        t+=size;
    }
    while(n>1){
        unsigned best=INVALID,where=0,merged=0;
        for(unsigned j=1;j<n;j++){
            Merge *m=pair_slot(ids[j-1],ids[j]);
            if(m->rank&&m->id>=107&&m->rank<best){
                best=m->rank;where=j;merged=m->id;
            }
        }
        if(best==INVALID)break;
        ids[where-1]=merged;
        for(unsigned j=where; j+1<n; j++)ids[j]=ids[j+1];
        n--;
    }
    if(n>G_CONTEXT-p->n)return 0;
    for(unsigned j=0;j<n;j++)p->ids[p->n++]=ids[j];
    return 1;
}
int gemma_turn(GPrompt *p,unsigned role,const char *text){
    if(!tok||!p||!(role==G_USER||role==G_MODEL||role==G_SYSTEM))return 0;
    if(!p->n)append_id(p,2);
    if(!append_id(p,105)||!append_id(p,role)||!append_id(p,107))return 0;
    return text?(gemma_text(p,text)&&append_id(p,106)&&append_id(p,107)):role==G_MODEL;
}
static int decode_text(unsigned id,char *out,unsigned *used,unsigned cap){
    if(id<107||id>=G_VOCAB)return 0;
    const uint8_t *t=piece(id);
    unsigned n=length(t),k=*used;
    if(k+n>=cap)return 0;
    if(id>=238&&id<494){
        if(id-238>=32||id-238==10)out[k++]=(char)(id-238);
    }else for(unsigned j=0;j<n;j++){
        if(j+2<n&&t[j]==0xe2&&t[j+1]==0x96&&t[j+2]==0x81){out[k++]=' ';j+=2;}
        else if(t[j]>=32||t[j]=='\n'||t[j]=='\t')out[k++]=(char)t[j];
    }
    out[k]=0;*used=k;return 1;
}
