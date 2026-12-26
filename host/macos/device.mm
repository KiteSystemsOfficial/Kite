// Mac VM backend for the optional Kite numeric and 2D queues.
// Processes only fixed-format array operations. No command interpreter.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include "gpu.h"
#include "ai/gemma/layout.h"
static NSString *source=@
#include "shaders.h"
;
static id<MTLDevice> device;
static id<MTLCommandQueue> commands;
static id<MTLComputePipelineState> pipeline[10];
static id<MTLBuffer> bus;
static uint8_t *pages;
static int disk;
static uint32_t counts[7];
static bool profile;
static double deviceTime[7],elapsed[7];
static const uint64_t fileOffset=68ULL<<20;
static const uint64_t endModel=GEMMA_SIZE;
struct WeightSet {
    uint64_t start,limit;
    id<MTLBuffer> buffer;
    bool wrap(uint64_t begin,uint64_t end){
        size_t page=getpagesize();
        start=begin&~(page-1);limit=end;
        size_t bytes=(end-start+page-1)&~(page-1);
        if(end>GEMMA_SIZE||!bytes||bytes>device.maxBufferLength)return false;
        void *m=mmap(NULL,bytes,PROT_READ,MAP_SHARED,disk,fileOffset+start);
        if(m==MAP_FAILED)return false;
        buffer=[device newBufferWithBytesNoCopy:m length:bytes options:MTLResourceStorageModeShared
          deallocator:^(void *p,NSUInteger n){munmap(p,n);}];
        if(!buffer)munmap(m,bytes);
        return !!buffer;
    }
};
static WeightSet sets[44];
// Match every request against the compiled model layout before indexing its file.
static WeightSet *tensor(const KGQueue &q){
    if(q.op==KG_F16)return q.offset==G_PER_LAYER_MODEL_PROJ&&q.cols==2560&&q.rows==10752&&q.batch==1?&sets[42]:nullptr;
    if(q.op==KG_Q6)return q.offset==G_TOKEN_EMBD&&q.cols==2560&&q.rows==262144&&q.batch==1?&sets[43]:nullptr;
    if(q.op!=KG_Q4||!q.batch||q.batch>32)return nullptr;
    for(unsigned i=0;i<42;i++){
        auto &a=g_layers[i];auto &s=sets[i];
        auto offset=q.offset;
        if(offset<s.start||offset>=s.limit)continue;
        uint32_t d=i%6==5?512:256;
        auto ok=[&](uint64_t o,uint32_t w,uint32_t h){return offset==o&&q.cols==w&&q.rows==h;};
        if(ok(a.attn_q,2560,8*d)||ok(a.attn_output,8*d,2560)||
           (i<24&&(ok(a.attn_k,2560,2*d)||ok(a.attn_v,2560,2*d)))||
           ok(a.ffn_gate,2560,10240)||ok(a.ffn_up,2560,10240)||ok(a.ffn_down,10240,2560)||
           ok(a.inp_gate,2560,256)||ok(a.proj,256,2560)){
            if(offset+uint64_t(q.cols/32)*q.rows*18>s.limit)return nullptr;
            return &s;
        }
    }
    return nullptr;
}
#include "encode.inc"
static bool submit(KGQueue q,bool video){
    @autoreleasepool{
        WeightSet *set=nullptr;
        if(video){
            if(q.op!=KG_FILL&&q.op!=KG_COPY)return false;
            if(!q.w||q.w>2560||q.x>2560-q.w||!q.h||q.h>1600||q.y>1600-q.h)return false;
            if(q.op==KG_COPY&&(q.cols<2||q.rows<2||q.cols>4096||q.rows>4096||
               uint64_t(q.cols)*q.rows*4>KG_BYTES-KG_PIXELS))return false;
        }else if(q.op==KG_LAYER){
            if(q.offset>=42||q.cols!=(q.offset%6==5?512u:256u)||
               !q.batch||q.batch>32||q.rows>512u-q.batch)return false;
        }else if(!(set=tensor(q)))return false;
        double start=profile?CFAbsoluteTimeGetCurrent():0;
        id<MTLCommandBuffer> cb=[commands commandBuffer];
        id<MTLComputeCommandEncoder> enc=[cb computeCommandEncoder];
        if(!cb||!enc)return false;
        if(video){
            uint32_t rect[]={q.x,q.y,q.w,q.h,q.colour,q.op==KG_FILL?0:q.cols,q.rows};
            [enc setComputePipelineState:pipeline[4]];
            [enc setBuffer:bus offset:KG_VIDEO atIndex:0];
            [enc setBuffer:bus offset:KG_PIXELS atIndex:1];
            [enc setBytes:rect length:sizeof rect atIndex:2];
            [enc dispatchThreads:MTLSizeMake(q.w,q.h,1) threadsPerThreadgroup:MTLSizeMake(16,8,1)];
        }else if(q.op==KG_LAYER){
            encodeLayer(enc,q);
        }else{
            uint32_t shape[]={q.cols,q.rows,q.batch,0};
            [enc setComputePipelineState:pipeline[q.op]];
            [enc setBuffer:set->buffer offset:q.offset-set->start atIndex:0];
            [enc setBuffer:bus offset:KG_INPUT atIndex:1];
            [enc setBuffer:bus offset:KG_OUTPUT atIndex:2];
            [enc setBytes:shape length:sizeof shape atIndex:3];
            [enc dispatchThreads:MTLSizeMake(q.rows*32*((q.batch+3)/4),1,1) threadsPerThreadgroup:MTLSizeMake(128,1,1)];
        }
        [enc endEncoding];[cb commit];[cb waitUntilCompleted];
        if(cb.status!=MTLCommandBufferStatusCompleted)return false;
        if(profile){
            elapsed[q.op]+=CFAbsoluteTimeGetCurrent()-start;
            deviceTime[q.op]+=cb.GPUEndTime-cb.GPUStartTime;
        }
        counts[q.op]++;
        return true;
    }
}
// Fault in immutable tensor mappings while the first question is being
// written. No generation, blank prompt or recording of input. Real work
// takes priority after each short command buffer.
static bool warmWindow(unsigned index){
    @autoreleasepool{
        auto scratch=[device newBufferWithLength:256 options:MTLResourceStorageModePrivate];
        id<MTLCommandBuffer> cb=[commands commandBuffer];
        auto blit=[cb blitCommandEncoder];
        if(!scratch||!cb||!blit)return false;
        [blit copyFromBuffer:sets[index].buffer sourceOffset:0 toBuffer:scratch destinationOffset:0 size:4];
        [blit endEncoding];[cb commit];[cb waitUntilCompleted];
        return cb.status==MTLCommandBufferStatusCompleted;
    }
}
static void serve(bool video){
    auto q=(KGQueue*)(pages+(video?KG_RENDER:0));
    uint32_t finished=0;
    unsigned quiet=0,prepared=0;
    auto display=(KGQueue*)(pages+KG_RENDER);
    for(;;){
        auto seq=__atomic_load_n(&q->submitted,__ATOMIC_ACQUIRE);
        if(seq!=finished){
            KGQueue copy;
            memcpy(&copy,q,sizeof copy);
            q->success=seq==finished+1&&submit(copy,video);
            if(!video&&!q->success)memset(pages+KG_INPUT,0,KG_RENDER-KG_INPUT);
            __atomic_store_n(&q->completed,seq,__ATOMIC_RELEASE);
            finished=seq;quiet=0;
        }else if(!video&&__atomic_load_n(&q->discard,__ATOMIC_ACQUIRE)){
            memset(pages+KG_INPUT,0,KG_RENDER-KG_INPUT);
            return;
        }else if(!video&&!finished&&prepared<44&&__atomic_load_n(&display->prepare,__ATOMIC_ACQUIRE)){
            if(!warmWindow(prepared==0?42:prepared==43?43:prepared-1))prepared=44;
            else prepared++;
        }else if(quiet++>1000){
            usleep(quiet>1040?3000:80);
            if(quiet>1100)quiet=1100;
        }
    }
}
int main(int argc,char **argv){
    struct rlimit noCore={0,0}; setrlimit(RLIMIT_CORE,&noCore);
    if(argc!=3)return 1;
    @autoreleasepool{
        struct stat st;
        int fd=atoi(argv[1]);
        if(fd<3||fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size!=KG_BYTES||st.st_nlink)return 2;
        profile=getenv("KITE_TIMING")!=nullptr;
        disk=open(argv[2],O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
        if(disk<0||fstat(disk,&st)||!S_ISREG(st.st_mode)||st.st_size!=5252LL*KG_M)return 3;
        device=MTLCreateSystemDefaultDevice();
        if(!device||!device.hasUnifiedMemory)return 4;
        commands=[device newCommandQueue];
        NSError *error=nil;
        MTLCompileOptions *opts=[MTLCompileOptions new];
        opts.fastMathEnabled=NO;
        auto lib=[device newLibraryWithSource:source options:opts error:&error];
        if(!lib){fprintf(stderr,"%s\n",error.localizedDescription.UTF8String);return 5;}
        NSArray *names=@[@"project",@"embed",@"scorePacked",@"surface",@"residual",@"heads",@"attend",@"gate",@"projectOne"];
        for(int i=1;i<=9;i++){
            auto fn=[lib newFunctionWithName:names[i-1]];
            if(!fn)return 6;
            pipeline[i]=[device newComputePipelineStateWithFunction:fn error:&error];
            if(!pipeline[i]||pipeline[i].threadExecutionWidth!=32||pipeline[i].maxTotalThreadsPerThreadgroup<256)return 7;
        }
        pages=(uint8_t*)mmap(NULL,KG_BYTES,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        if(pages==MAP_FAILED)return 8;
        bus=[device newBufferWithBytesNoCopy:pages length:KG_BYTES options:MTLResourceStorageModeShared deallocator:nil];
        if(!bus)return 9;
        for(int i=0;i<42;i++){
            auto base=[](int i){auto &a=g_layers[i];return a.attn_k?a.attn_k:a.attn_norm;};
            if(!sets[i].wrap(base(i),i<41?base(i+1):endModel))return 10;
        }
        if(!sets[42].wrap(G_PER_LAYER_MODEL_PROJ,G_PER_LAYER_PROJ_NORM)||
           !sets[43].wrap(G_TOKEN_EMBD,G_TOKEN_EMBD+262144ULL*2100))return 11;
        for(unsigned n : {0u,KG_RENDER})((KGQueue*)(pages+n))->magic=KG_ID;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{serve(false);});
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0),^{serve(true);});
        puts("READY");fflush(stdout);
        char signal;
        while(read(STDIN_FILENO,&signal,1)>0){}
        fprintf(stderr,"Kite Metal completed %u Q4, %u projection, %u vocabulary, %u surface, %u fills, %u combined layers\n",
                counts[1],counts[2],counts[3],counts[4],counts[5],counts[6]);
        if(profile)for(int i=1;i<=6;i++)if(counts[i])
            fprintf(stderr,"operation %d, %u calls, %.3fs waiting, %.3fs GPU\n",i,counts[i],elapsed[i],deviceTime[i]);
        _exit(0);
    }
}
