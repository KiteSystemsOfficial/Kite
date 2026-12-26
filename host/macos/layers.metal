// All dimensions and buffer offsets are chosen in the host encoder from the
// verified model layout. One 256-lane workgroup contains eight SIMD groups.
struct Layer {uint at,d,heads,stage;};
inline float groupSum(float v,threadgroup float *tmp,uint i){
    float t=simd_sum(v);
    if((i&31)==0)tmp[i/32]=t;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float z=simd_sum((i&31)<8?tmp[i&31]:0.0f);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    return z;
}
inline float groupMax(float v,threadgroup float *tmp,uint i){
    float t=simd_max(v);
    if((i&31)==0)tmp[i/32]=t;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float z=simd_max((i&31)<8?tmp[i&31]:-1.0e35f);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    return z;
}
inline void pack32(device uchar *dst,uint i,float value){
    float peak=max(1.e-20f,simd_max(abs(value)));
    ((device short*)dst)[i]=short(value*(32760.f/peak));
    if((i&31)==0)((device float*)(dst+20480))[i/32]=peak/32760.f;
}
// Stages 0..3 respectively prepare attention, feed-forward, per-layer
// conditioning and the final residual. No readback between projections.
kernel void residual(device float *state [[buffer(0)]],
                     device const float *y [[buffer(1)]],
                     device const float *scale [[buffer(2)]],
                     device const float *extra [[buffer(3)]],
                     device uchar *dest [[buffer(4)]],
                     constant Layer &l [[buffer(5)]],
                     uint h [[threadgroup_position_in_grid]],
                     uint i [[thread_index_in_threadgroup]]){
    threadgroup float tmp[8];
    device float *x=state+2560*h;
    float t=0,a[10];
    for(uint m=0;m<10;m++){
        uint j=i+m*256;
        a[m]=l.stage?y[h*2560+j]:x[j];
        t+=a[m]*a[m];
    }
    float inv=1.f/sqrt(groupSum(t,tmp,i)/2560.f+1.e-6f);
    float sum=0;
    for(uint m=0;m<10;m++){
        uint j=i+m*256;
        a[m]=(a[m]*inv)*scale[j];
        if(l.stage){
            a[m]+=x[j];
            x[j]=l.stage==3?a[m]*extra[0]:a[m];
            sum+=a[m]*a[m];
        }
    }
    if(l.stage==3)return;
    if(l.stage==1){
        inv=1.f/sqrt(groupSum(sum,tmp,i)/2560.f+1.e-6f);
        for(uint m=0;m<10;m++)a[m]=(a[m]*inv)*extra[i+256*m];
    }
    for(uint m=0;m<10;m++)pack32(dest+21760*h,i+256*m,a[m]);
}
kernel void heads(device float *raw [[buffer(0)]],
                  device const float *qnorm [[buffer(1)]],device const float *knorm [[buffer(2)]],
                  device const float *angles [[buffer(3)]],
                  device float *keys [[buffer(4)]],device float *values [[buffer(5)]],
                  constant Layer &l [[buffer(6)]],uint id [[threadgroup_position_in_grid]],
                  uint i [[thread_index_in_threadgroup]]){
    threadgroup float tmp[8];
    uint h=id/l.heads,head=id%l.heads,d=l.d;
    // Q, K, V occupy disjoint packed vectors at fixed offsets.
    device float *input=raw+(head<8?(8*h+head)*d:
       (head<10?131072u:163840u)+(2*h+(head&1))*d);
    float a=0,b=0;
    if(i<d/2){a=input[i];b=input[d/2+i];}
    float inv=1.f/sqrt(groupSum(a*a+b*b,tmp,i)/float(d)+1.e-6f);
    if(i>=d/2)return;
    a*=inv;b*=inv;
    if(head<10){
        device const float *norm=head<8?qnorm:knorm;
        a*=norm[i];b*=norm[i+d/2];
        if(i<(d==512?64u:128u)){
            float c=angles[h*d+i],s=angles[h*d+i+d/2];
            float t=c*a-s*b;b=c*b+s*a;a=t;
        }
    }
    device float *out=head<8?input:(head<10?keys:values)+((l.at+h)*2+(head&1))*d;
    out[i]=a;out[i+d/2]=b;
}
kernel void attend(device const float *query [[buffer(0)]],
                   device const float *keys [[buffer(1)]],device const float *values [[buffer(2)]],
                   device uchar *dest [[buffer(3)]],constant Layer &l [[buffer(4)]],
                   uint id [[threadgroup_position_in_grid]],uint i [[thread_index_in_threadgroup]]){
    threadgroup float tmp[8],scores[512];
    uint h=id/8,head=id%8,d=l.d,n=l.at+h+1;
    device const float *q=query+id*d;
    float top=-1.e35f;
    for(uint j=i/32;j<n;j+=8){
        device const float *k=keys+(j*2+head/4)*d;
        float sum=0;
        for(uint x=i&31;x<d;x+=32)sum+=q[x]*k[x];
        sum=simd_sum(sum);
        if(!(i&31))scores[j]=sum;
        top=max(top,sum);
    }
    top=groupMax(top,tmp,i);
    float s=0;
    for(uint j=i;j<n;j+=256){float v=exp(scores[j]-top);scores[j]=v;s+=v;}
    float inv=1.f/groupSum(s,tmp,i);
    float a=0,b=0;
    for(uint j=0;j<n;j++){
        device const float *v=values+(j*2+head/4)*d;
        float f=scores[j]*inv;
        a+=f*v[i];
        if(d==512)b+=f*v[i+256];
    }
    pack32(dest+21760*h,head*d+i,a);
    if(d==512)pack32(dest+21760*h,head*d+i+256,b);
}
kernel void gate(device const float *a [[buffer(0)]],device const float *b [[buffer(1)]],
                 device uchar *dest [[buffer(2)]],constant uint &width [[buffer(3)]],
                 uint tid [[thread_position_in_grid]]){
    float v=a[tid];
    float g=v/(1.f+exp(clamp(-1.59576912f*v*(1.f+.044715f*v*v),-86.f,86.f)));
    pack32(dest+21760*(tid/width),tid%width,g*b[tid]);
}
