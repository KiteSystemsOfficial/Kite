// Native build utility. Its only inputs are source literals and the pinned
// model. It cannot read profiles and does not store model outputs or replies.
#include <stdio.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "ai/gemma/gemma.c"
#include "instructions.h"
static int writeBytes(const void *p,size_t n){return fwrite(p,1,n,stdout)==n;}
int main(int argc,char **argv){
    if(argc!=2||sizeof(float)!=4||sizeof(unsigned)!=4)return 1;
    int fd=open(argv[1],O_RDONLY);
    if(fd<0)return 2;
    const void *model=mmap(NULL,GEMMA_SIZE,PROT_READ,MAP_PRIVATE,fd,0);
    close(fd);
    if(model==MAP_FAILED)return 3;
    void *arena;
    if(posix_memalign(&arena,64,G_RAM_MB<<20))return 4;
    memset(arena,0,G_RAM_MB<<20);
    if(!gemma_init(model,GEMMA_SIZE,arena,G_RAM_MB<<20))return 4;
    unsigned head[]={0x3153464b,sizeof(fixed)/sizeof(*fixed),KV_ROW,24};
    if(!writeBytes(head,sizeof head))return 5;
    for(unsigned i=0;i<head[1];i++){
        GPrompt p={0};
        if(!gemma_turn(&p,G_SYSTEM,fixed[i])||p.n<8)return 6;
        // Omit the turn terminator. Terminal may append additional rules
        // and the caller always processes any nonmatching suffix itself.
        p.n-=2;
        if(!gemma_begin(&p))return 7;
        for(g->at=0;g->at<p.n;g->at+=g->batch){
            g->batch=p.n-g->at>G_BATCH?G_BATCH:p.n-g->at;
            for(unsigned h=0;h<g->batch;h++)embedding(h);
            for(unsigned j=0;j<24;j++)transform(j);
        }
        for(unsigned j=0;j<p.n;j++)for(unsigned k=0;k<KV_ROW;k++)
            if(!isfinite(g->key[j][k])||!isfinite(g->value[j][k]))return 8;
        fprintf(stderr,"Public instruction block %u, %u tokens\n",i+1,p.n);
        if(!writeBytes(&p.n,4)||!writeBytes(p.ids,4*p.n)||
           !writeBytes(g->key,sizeof(g->key[0])*p.n)||
           !writeBytes(g->value,sizeof(g->value[0])*p.n))return 9;
    }
    return fflush(stdout)!=0;
}
