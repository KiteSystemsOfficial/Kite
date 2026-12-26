// Fixed synthetic examples for the ARM network worker. No network calls.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define HOST_TEST
#include "../src/policy.c"

static void address(B *p,unsigned v){
    for(unsigned i=0;i<4;i++)p[i]=v>>(24-i*8);
}
static Packet example(unsigned ip,int out,unsigned proto,unsigned port){
    Packet p={.out=out,.size=66};
    p.bytes[24]=8;
    B *b=p.bytes+26;
    b[0]=0x45;b[3]=40;b[9]=proto;
    address(b+12,out?0x0a00020f:ip);
    address(b+16,out?ip:0x0a00020f);
    b[out?22:20]=port>>8;b[out?23:21]=port;
    return p;
}
int main(void){
    const unsigned deny[]={0,0x0a000202,0x7f000001,0xa9fe1234,0xc0a80001,0xac100007,0x64400001,0xe000000a,0xffffffff};
    for(int dir=0;dir<=1;dir++){
        Packet p=example(0x08080808,dir,6,443);
        assert(check(&p));p.bytes[32]=32;assert(!check(&p));
        p=example(0x01010101,dir,6,80);assert(check(&p));
        p=example(0x0a000203,dir,17,53);assert(check(&p));
        p=example(0x0a000203,dir,6,443);assert(!check(&p));
        p=example(0x08080808,dir,17,53);assert(!check(&p));
        p=example(0x08080808,dir,6,25);assert(!check(&p));
        for(unsigned i=0;i<sizeof deny/sizeof *deny;i++){
            p=example(deny[i],dir,6,443);assert(!check(&p));
        }
        p=example(0x01010101,dir,6,443);
        for(unsigned i=0;i<66;i++){p.size=i;assert(!check(&p));}
        p.size=PACKET_CAP+1;assert(!check(&p));
    }
    puts("PASS — DNS, public web ports, address restrictions, truncated and fragmented packets");
}
