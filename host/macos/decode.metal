// Decode adjacent rows together and share the input vector loads. A Q4_0 block is only two-byte
// aligned. Fetch the packed data as shorts without crossing its boundary.
inline uchar4 bytes4(device const ushort *p){
    return as_type<uchar4>(ushort2(p[0],p[1]));
}
kernel void projectOne(device const ushort *w [[buffer(0)]],
                       device const short4 *x [[buffer(1)]],
                       device float *out [[buffer(2)]],
                       constant Shape &s [[buffer(3)]],
                       uint tid [[thread_position_in_grid]],uint lane [[thread_index_in_simdgroup]]){
    uint row=tid/32*2,blocks=s.width/32;
    device const float *scales=(device const float*)(x+2560);
    float2 sum=0;
    for(uint k=lane;k<blocks;k+=32){
        device const ushort *a=w+9*(row*blocks+k);
        device const ushort *b=a+9*blocks;
        int4 u0=0,u1=0;
        for(uint j=0;j<4;j++){
            uchar4 p=bytes4(a+1+2*j),q=bytes4(b+1+2*j);
            int4 lo=int4(x[k*8+j]),hi=int4(x[k*8+j+4]);
            u0+=(int4(p&15)-8)*lo+(int4(p>>4)-8)*hi;
            u1+=(int4(q&15)-8)*lo+(int4(q>>4)-8)*hi;
        }
        float2 m=float2(as_type<half>(a[0]),as_type<half>(b[0]))*scales[k];
        sum+=float2(u0.x+u0.y+u0.z+u0.w,u1.x+u1.y+u1.z+u1.w)*m;
    }
    sum=simd_sum(sum);
    if(!lane){out[row]=sum.x;out[row+1]=sum.y;}
}
// Two Q6_K blocks per SIMD iteration. Reuse each byte of high bits in
// all four quarters and load one contiguous float4 per quarter.
kernel void scorePacked(device const ushort *w [[buffer(0)]],
                        device const float4 *x [[buffer(1)]],
                        device float *out [[buffer(2)]],constant Shape &s [[buffer(3)]],
                        uint tid [[thread_position_in_grid]],uint lane [[thread_index_in_simdgroup]]){
    uint row=tid/32,part=(lane>>3)&1,slot=lane&7;
    float4 total=0;
    for(uint k=lane/16;k<10;k+=2){
        device const ushort *p=w+(row*10+k)*105;
        uchar4 hi=bytes4(p+64+2*(lane&15));
        uchar4 lo=bytes4(p+32*part+2*slot);
        uchar4 next=bytes4(p+32*part+2*slot+16);
        float mult=float(as_type<half>(p[104]));
        device const char *sc=(device const char*)(p+96)+8*part+(slot>>2);
        device const float4 *v=x+k*64+32*part+slot;
        int4 q0=int4((lo&15)|((hi&3)<<4))-32;
        int4 q1=int4((next&15)|((hi&12)<<2))-32;
        int4 q2=int4((lo>>4)|(hi&48))-32;
        int4 q3=int4((next>>4)|((hi&192)>>2))-32;
        total+=v[0]*(float4(q0)*(mult*sc[0]));
        total+=v[8]*(float4(q1)*(mult*sc[2]));
        total+=v[16]*(float4(q2)*(mult*sc[4]));
        total+=v[24]*(float4(q3)*(mult*sc[6]));
    }
    float score=simd_sum(total.x+total.y+total.z+total.w);
    if(!lane)out[row]=score;
}
