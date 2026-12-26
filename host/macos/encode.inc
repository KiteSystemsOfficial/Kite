// Every shader and byte range is selected by the device. The worker
// supplies only a layer index, batch size and position in its context.
enum { Residual=5, Heads, Attend, Gate };
struct LayerShape {uint32_t at,d,heads,stage;};
static void encodeLayer(id<MTLComputeCommandEncoder> e,const KGQueue &q){
    auto &a=g_layers[q.offset];
    auto &set=sets[q.offset];
    uint32_t b=q.batch,d=q.cols;
    bool newKV=q.offset<24;
    LayerShape l={q.rows,d,newKV?12u:8u,0};
    auto work=[&](uint32_t idx,unsigned off){[e setBuffer:bus offset:off atIndex:idx];};
    auto tensorAt=[&](uint32_t idx,uint64_t off){[e setBuffer:set.buffer offset:off-set.start atIndex:idx];};
    auto dispatch=[&](unsigned n,unsigned size){
        [e dispatchThreads:MTLSizeMake(n,1,1) threadsPerThreadgroup:MTLSizeMake(size,1,1)];
    };
    auto project=[&](uint64_t off,uint32_t in,uint32_t out,uint32_t result=KG_OUTPUT){
        const uint32_t shape[]={in,out,b,0};
        [e setComputePipelineState:pipeline[b==1?9:KG_Q4]];
        tensorAt(0,off);work(1,KG_INPUT);work(2,result);
        [e setBytes:shape length:sizeof shape atIndex:3];
        dispatch(b==1?16*out:32*out*((b+3)/4),128);
    };
    auto vector=[&](uint32_t stage,uint64_t norm,uint64_t extra){
        l.stage=stage;
        [e setComputePipelineState:pipeline[Residual]];
        work(0,KG_X);work(1,KG_OUTPUT);tensorAt(2,norm);tensorAt(3,extra);work(4,KG_INPUT);
        [e setBytes:&l length:sizeof l atIndex:5];
        dispatch(256*b,256);
    };
    auto gate=[&](uint32_t w,unsigned other){
        [e setComputePipelineState:pipeline[Gate]];
        work(0,KG_OUTPUT);work(1,other);work(2,KG_INPUT);
        [e setBytes:&w length:sizeof w atIndex:3];
        dispatch(w*b,128);
    };
    vector(0,a.attn_norm,a.attn_norm);
    project(a.attn_q,2560,8*d);
    if(newKV){
        project(a.attn_k,2560,2*d,KG_OUTPUT+524288);
        project(a.attn_v,2560,2*d,KG_OUTPUT+655360);
    }
    [e setComputePipelineState:pipeline[Heads]];
    work(0,KG_OUTPUT);tensorAt(1,a.attn_q_norm);
    tensorAt(2,newKV?a.attn_k_norm:a.attn_q_norm);
    work(3,KG_ROTARY);work(4,KG_KEYS);work(5,KG_VALUES);
    [e setBytes:&l length:sizeof l atIndex:6];
    dispatch(256*l.heads*b,256);
    [e setComputePipelineState:pipeline[Attend]];
    work(0,KG_OUTPUT);work(1,KG_KEYS);work(2,KG_VALUES);work(3,KG_INPUT);
    [e setBytes:&l length:sizeof l atIndex:4];
    dispatch(256*8*b,256);
    project(a.attn_output,8*d,2560);
    vector(1,a.post_attention_norm,a.ffn_norm);
    project(a.ffn_gate,2560,10240);
    project(a.ffn_up,2560,10240,KG_UP);
    gate(10240,KG_UP);
    project(a.ffn_down,10240,2560);
    vector(2,a.post_ffw_norm,a.post_ffw_norm);
    project(a.inp_gate,2560,256);
    gate(256,KG_SIDE);
    project(a.proj,256,2560);
    vector(3,a.post_norm,a.layer_output_scale);
}
