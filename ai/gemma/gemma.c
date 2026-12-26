// Freestanding Google Gemma 4 E4B text runner. This intentionally supports
// one digest-pinned layout. No file-supplied shapes or executable code.
#include "gemma.h"
static const uint8_t *weights;
#include "tokenizer.inc"
#include "math.inc"
enum { D=G_WIDTH, LAYERS=42, P=256, FF=G_FF, KV_ROW=14336 };
typedef struct {
    Tokenizer tokenizer;
    float key[G_CONTEXT][KV_ROW],value[G_CONTEXT][KV_ROW];
    Activation act[G_BATCH];
    float x[G_BATCH][D],y[G_BATCH][D],z[G_BATCH][D];
    float query[G_BATCH][4096],k[G_BATCH][1024],v[G_BATCH][1024];
    float gate[G_BATCH][FF],up[G_BATCH][FF],ple[G_BATCH][G_PLE],small[G_BATCH][P];
    float logits_in[D],projection[G_PLE];
    unsigned ids[G_CONTEXT],count,at,batch,layer,output_id,argmax,used,generated;
#ifdef KITE_ARM_FAST
    unsigned cached;
    float scores[G_VOCAB];
#endif
    float best;
    char reply[1025];
} Runner;
_Static_assert(sizeof(Runner)<=G_RAM_MB*1048576,"E4B memory budget");
static Runner *g;
static const float *vector_at(uint64_t offset){return (const float*)(weights+offset);}
int gemma_init(const void *data,uint64_t bytes,void *arena,size_t space){
    g=0;tok=0;
    if(!data||!arena||bytes!=GEMMA_SIZE||space<sizeof(Runner)||((uintptr_t)arena&15))return 0;
    weights=data;
    if(weights[0]!='G'||weights[1]!='G'||weights[2]!='U'||weights[3]!='F'||weights[4]!=3)return 0;
    half_init();
    tok=arena;
    for(unsigned j=0;j<sizeof(Tokenizer);j++)((uint8_t*)tok)[j]=0;
    if(!tokens_init()){tok=0;return 0;}
    g=arena;
#ifdef KITE_ARM_FAST
    g->cached=0;
#endif
    g->count=0;g->reply[0]=0;return 1;
}
static void embedding(unsigned h){
    unsigned id=g->ids[g->at+h];
    float *x=g->x[h],*p=g->ple[h],*proj=g->projection;
    q6_row(weights+G_TOKEN_EMBD+(uint64_t)id*(D/256*210),x,D);
    q6_row(weights+G_PER_LAYER_TOKEN_EMBD+(uint64_t)id*(G_PLE/256*210),p,G_PLE);
    // Per-layer embedding projection uses the unscaled input vector.
#ifdef KITE_ARM_FAST
    parallel((Rows){weights+G_PER_LAYER_MODEL_PROJ,0,proj,x,D,0,G_PLE,1});
#else
    const uint16_t *a=(const uint16_t*)(weights+G_PER_LAYER_MODEL_PROJ);
    for(unsigned i=0;i<G_PLE;i++,a+=D){
        float s0=0,s1=0,s2=0,s3=0;
        for(unsigned j=0;j<D;j+=4){
            s0+=x[j]*half[a[j]];s1+=x[j+1]*half[a[j+1]];
            s2+=x[j+2]*half[a[j+2]];s3+=x[j+3]*half[a[j+3]];
        }
        proj[i]=(s0+s1)+(s2+s3);
    }
#endif
    for(unsigned i=0;i<G_PLE;i+=P)
        norm(proj+i,proj+i,vector_at(G_PER_LAYER_PROJ_NORM),P,1.e-6f);
    for(unsigned j=0;j<G_PLE;j++)p[j]=(proj[j]+16*p[j])*.70710678118655f;
    for(unsigned j=0;j<D;j++)x[j]*=50.5964425627f;
}
static void attention(unsigned h,unsigned layer,unsigned d,const GLayer *a){
    unsigned pos=g->at+h;
    // The last 18 layers reuse the most recent K/V of the matching kind.
    unsigned source=layer<24?layer:(d==512?23:22);
    unsigned start=(source/6)*3584+(source%6)*512;
    float *q=g->query[h];
    if(layer<24){
        for(unsigned i=0;i<2;i++){
            float *k=&g->key[pos][start+i*d],*v=&g->value[pos][start+i*d];
            norm(k,g->k[h]+i*d,vector_at(a->attn_k_norm),d,1e-6f);
            norm(v,g->v[h]+i*d,0,d,1e-6f);rotate_heads(k,d,pos);
        }
    }
    for(unsigned head=0;head<8;head++,q+=d){
        float scores[G_CONTEXT],top=-1e35f;
        unsigned offset=start+(head/4)*d;
        norm(q,q,vector_at(a->attn_q_norm),d,1e-6f);rotate_heads(q,d,pos);
        for(unsigned j=0;j<=pos;j++){
            const float *k=g->key[j]+offset;
            float s=0;
            for(unsigned i=0;i<d;i++)s+=q[i]*k[i];
            scores[j]=s;if(s>top)top=s;
        }
        float total=0;
        for(unsigned j=0;j<=pos;j++){scores[j]=fast_exp(scores[j]-top);total+=scores[j];}
        for(unsigned i=0;i<d;i++)q[i]=0;
        for(unsigned j=0;j<=pos;j++){
            float weight=scores[j]/total;
            for(unsigned i=0;i<d;i++)q[i]+=weight*g->value[j][offset+i];
        }
    }
}
#ifdef KITE_ARM_FAST
#include "graph.inc"
#endif
#define FOR_BATCH for(unsigned h=0;h<batch;h++)
#define PROJECT(offset,field,in,out) linear(weights+a->offset,g->field[0],sizeof(g->field[0])/sizeof(float),g->act,in,out,batch)
static void transform(unsigned layer){
#ifdef KITE_ARM_FAST
    if(layerOnDevice(layer))return;
#endif
    const GLayer *a=g_layers+layer;
    unsigned d=layer%6==5?512:256,batch=g->batch;
    FOR_BATCH {
        norm(g->y[h],g->x[h],vector_at(a->attn_norm),D,1e-6f);
        quant(&g->act[h],g->y[h],D);
    }
    PROJECT(attn_q,query,D,8*d);
    if(layer<24){
        PROJECT(attn_k,k,D,2*d);
        PROJECT(attn_v,v,D,2*d);
    }
    FOR_BATCH {
        attention(h,layer,d,a);
        quant(&g->act[h],g->query[h],8*d);
    }
    PROJECT(attn_output,y,8*d,D);
    FOR_BATCH {
        norm(g->y[h],g->y[h],vector_at(a->post_attention_norm),D,1e-6f);
        for(unsigned j=0;j<D;j++)g->x[h][j]+=g->y[h][j];
        norm(g->y[h],g->x[h],vector_at(a->ffn_norm),D,1e-6f);
        quant(&g->act[h],g->y[h],D);
    }
    PROJECT(ffn_gate,gate,D,FF);
    PROJECT(ffn_up,up,D,FF);
    FOR_BATCH {
        for(unsigned j=0;j<FF;j++)g->up[h][j]*=gelu(g->gate[h][j]);
        quant(&g->act[h],g->up[h],FF);
    }
    PROJECT(ffn_down,y,FF,D);
    FOR_BATCH {
        norm(g->y[h],g->y[h],vector_at(a->post_ffw_norm),D,1e-6f);
        for(unsigned j=0;j<D;j++)g->x[h][j]+=g->y[h][j];
        quant(&g->act[h],g->x[h],D);
    }
    PROJECT(inp_gate,small,D,P);
    FOR_BATCH {
        for(unsigned j=0;j<P;j++)g->small[h][j]=gelu(g->small[h][j])*g->ple[h][layer*P+j];
        quant(&g->act[h],g->small[h],P);
    }
    PROJECT(proj,z,P,D);
    FOR_BATCH {
        norm(g->z[h],g->z[h],vector_at(a->post_norm),D,1e-6f);
        for(unsigned j=0;j<D;j++)g->x[h][j]=(g->x[h][j]+g->z[h][j])*(*vector_at(a->layer_output_scale));
    }
}
#undef PROJECT
#undef FOR_BATCH
// Greedy sampling. Gemma's final tanh cap preserves the argmax.
static void output_chunk(void){
    const uint8_t *src=weights+G_TOKEN_EMBD+(uint64_t)g->output_id*(D/256*210);
#ifdef KITE_ARM_FAST
    unsigned rows=4096;
    if(!g->output_id&&onDevice(&(Rows){src,0,g->scores,g->logits_in,D,0,G_VOCAB,0}))rows=G_VOCAB;
    else parallel((Rows){src,0,g->scores,g->logits_in,D,0,rows,0});
    for(unsigned j=0;j<rows;j++,g->output_id++){
        float result=g->scores[j];
#else
    float w[D];
    for(unsigned j=0;j<4096;j++,src+=D/256*210,g->output_id++){
        q6_row(src,w,D);
        float s0=0,s1=0,s2=0,s3=0;
        for(unsigned i=0;i<D;i+=4){
            s0+=g->logits_in[i]*w[i];s1+=g->logits_in[i+1]*w[i+1];
            s2+=g->logits_in[i+2]*w[i+2];s3+=g->logits_in[i+3]*w[i+3];
        }
        float result=(s0+s1)+(s2+s3);
#endif
        if(result>g->best){g->best=result;g->argmax=g->output_id;}
    }
}
#ifdef KITE_ARM_FAST
#include "restore.inc"
#endif
int gemma_begin(const GPrompt *p){
    if(!g||!p||!p->n||p->n>G_CONTEXT-G_REPLY)return 0;
    for(unsigned j=0;j<p->n;j++)if(p->ids[j]>=G_VOCAB)return 0;
    unsigned reuse=0;
#ifdef KITE_ARM_FAST
    // Only an identical sequence starting at token zero can be reused.
    // The last prompt token must still pass through the output layers.
    while(reuse+1<p->n&&reuse<g->cached&&p->ids[reuse]==g->ids[reuse])reuse++;
    reuse=restoreInstructions(p,reuse);
    g->cached=reuse;
#endif
    for(unsigned j=0;j<p->n;j++){
        g->ids[j]=p->ids[j];
    }
    g->at=reuse;g->layer=g->batch=g->used=g->generated=0;
    g->reply[0]=0;g->count=p->n;return 1;
}
int gemma_advance(GProgress *progress){
    if(!g||!g->count)return -1;
    if(progress)*progress=(GProgress){g->layer,g->at+g->batch,g->count};
    if(g->layer==0){
        embedding(g->batch++);
        if(g->batch==G_BATCH||g->at+g->batch==g->count)g->layer=1;
        return 0;
    }
    if(g->layer<=LAYERS){
        transform(g->layer-1);
        // No later layer writes a new key or value. Only the very last
        // prompt position can affect the next logit from here on.
        if(g->layer==24){
#ifdef KITE_ARM_FAST
            g->cached=g->at+g->batch;
#endif
            if(g->at+g->batch<g->count){
                g->at+=g->batch;g->batch=g->layer=0;return 0;
            }
            if(g->batch>1){
                unsigned last=g->batch-1;
                for(unsigned i=0;i<D;i++)g->x[0][i]=g->x[last][i];
                for(unsigned i=0;i<G_PLE;i++)g->ple[0][i]=g->ple[last][i];
                g->at+=last;g->batch=1;
            }
        }
        if(g->layer==LAYERS){
            norm(g->logits_in,g->x[0],vector_at(G_OUTPUT_NORM),D,1.e-6f);
            g->output_id=0;g->argmax=INVALID;g->best=-1e35f;
        }
        g->layer++;return 0;
    }
    output_chunk();
    if(g->output_id<G_VOCAB)return 0;
    unsigned id=g->argmax;
    if(id==INVALID){g->count=0;return -1;}
    if(!decode_text(id,g->reply,&g->used,sizeof g->reply)||++g->generated>=G_REPLY||g->count==G_CONTEXT){
        g->count=0;return g->used?2:-1;
    }
    g->at=g->count;g->ids[g->count++]=id;g->layer=g->batch=0;
    return 1;
}
const char *gemma_result(void){return g?g->reply:"";}
void gemma_cancel(void){
    if(!g)return;
#ifdef KITE_ARM_FAST
    // Wipe cached keys, values and all intermediate prompt data, retaining
    // only the immutable vocabulary index. This never writes to the model.
    volatile unsigned long *v=(volatile unsigned long*)g->key;
    size_t n=(sizeof *g - offsetof(Runner,key))/sizeof *v;
    while(n--)*v++=0;
    clearDevice();
#endif
    g->count=g->used=0;g->reply[0]=0;
}
