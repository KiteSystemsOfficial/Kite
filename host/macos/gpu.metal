#include <metal_stdlib>
using namespace metal;
struct Shape { uint width,rows,batch,pad; };
struct Rect { uint x,y,w,h,colour,sourceW,sourceH; };
// Each SIMD group computes four prompt positions for one row. The whole
// group reads the same packed weights, and each lane consumes 32 Q4s.
kernel void project(device const uchar *weights [[buffer(0)]],
                    device const uchar *vectors [[buffer(1)]],
                    device float *out [[buffer(2)]],
                    constant Shape &s [[buffer(3)]],
                    uint tid [[thread_position_in_grid]],
                    uint lane [[thread_index_in_simdgroup]]) {
    uint row=(tid/32)%s.rows,first=(tid/32)/s.rows*4;
    uint blocks=s.width/32;
    float4 total=0;
    for(uint j=lane;j<blocks;j+=32){
        device const uchar *p=weights+18*(row*blocks+j);
        float scale=float(*(device const half*)p);
        short4 a[8];
        for(uint k=0;k<4;k++){
            uchar4 n=uchar4(p[2+4*k],p[3+4*k],p[4+4*k],p[5+4*k]);
            a[k]=short4(n&15)-8;
            a[k+4]=short4(n>>4)-8;
        }
        for(uint i=0;i<4&&first+i<s.batch;i++){
            device const uchar *v=vectors+(first+i)*21760;
            device const short4 *x=(device const short4*)v+8*j;
            int4 dot=0;
            for(uint k=0;k<8;k++)dot+=int4(a[k])*int4(x[k]);
            float m=scale*((device const float*)(v+20480))[j];
            total[i]+=float(dot.x+dot.y+dot.z+dot.w)*m;
        }
    }
    float4 z=simd_sum(total);
    if(!lane)for(uint i=0;i<4&&first+i<s.batch;i++)out[(first+i)*s.rows+row]=z[i];
}
kernel void embed(device const half4 *w [[buffer(0)]],device const float4 *x [[buffer(1)]],
                  device float *out [[buffer(2)]],constant Shape &s [[buffer(3)]],
                  uint tid [[thread_position_in_grid]],uint lane [[thread_index_in_simdgroup]]){
    uint row=tid/32;
    float4 z=0;
    for(uint j=lane;j<s.width/4;j+=32)z+=float4(w[row*(s.width/4)+j])*x[j];
    float v=simd_sum(z.x+z.y+z.z+z.w);
    if(!lane)out[row]=v;
}
uint mixPair(uint a,uint b,uint t){
    uint rb=(a&0xff00ff)*(256-t)+(b&0xff00ff)*t+0x800080;
    uint g=(a&0xff00)*(256-t)+(b&0xff00)*t+0x8000;
    return ((rb>>8)&0xff00ff)|((g>>8)&0xff00);
}
kernel void surface(device uint *dst [[buffer(0)]],device const uint *src [[buffer(1)]],
                    constant Rect &r [[buffer(2)]],uint2 p [[thread_position_in_grid]]){
    uint v=r.colour;
    if(r.sourceW){
        if(r.sourceW==r.w&&r.sourceH==r.h)v=src[p.y*r.w+p.x]&0xffffff;
        else{
            uint2 wh=uint2(r.sourceW,r.sourceH);
            uint2 z=(2*p+1)*wh*128/uint2(r.w,r.h);
            z=clamp(z,uint2(128),wh*256-128)-128;
            uint2 ij=min(z>>8,wh-2);
            uint2 f=z-ij*256;
            device const uint *a=src+ij.y*r.sourceW+ij.x;
            v=mixPair(mixPair(a[0],a[1],f.x),mixPair(a[r.sourceW],a[r.sourceW+1],f.x),f.y);
        }
    }
    dst[(r.y+p.y)*2560+r.x+p.x]=v;
}
