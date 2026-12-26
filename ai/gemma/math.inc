// Scalar nonlinearities and 128-bit integer products.
// Group scales are applied after each integer dot.
typedef float F4 __attribute__((vector_size(16)));
typedef int32_t I4 __attribute__((vector_size(16)));
typedef int16_t I8 __attribute__((vector_size(16)));
typedef uint8_t B16 __attribute__((vector_size(16),aligned(1),may_alias));
typedef uint8_t B8 __attribute__((vector_size(8),aligned(1),may_alias));
static float half[65536];
static void half_init(void){
    for(unsigned j=0;j<65536;j++){
        unsigned e=(j>>10)&31,m=j&1023;
        union { uint32_t i; float f; } u={.i=((e+112)<<23)|(m<<13)};
        float f=e?u.f:(float)m*0x1p-24f;
        half[j]=j&32768?-f:f;
    }
}
static inline float f16(const uint8_t *b){return half[b[0]+256*b[1]];}
static inline float root(float x){
    return __builtin_sqrtf(x);
}
static float fast_exp(float x){
    if(x<=-86.f)return 0;
    if(x>86.f)x=86.f;
    int k=(int)(x*1.44269504f+(x>=0?.5f:-.5f));
    float r=x-k*.693145751953125f-k*1.42860677e-6f;
    union { uint32_t i;float f; } u={.i=(unsigned)(k+127)<<23};
    return u.f*(1+r*(1+r*(.5f+r*(.16666667f+r*(.041666667f+r*(.008333333f+r*.001388889f))))));
}
static inline float gelu(float v){
    return v/(1+fast_exp(-1.59576912f*v*(1.f+.044715f*v*v)));
}
static void norm(float *y,const float *x,const float *scale,unsigned n,float eps){
    float t=0;
    for(unsigned i=0;i<n;i++)t+=x[i]*x[i];
    float m=1.f/root(t/n+eps);
    for(unsigned i=0;i<n;i++)y[i]=m*x[i]*(scale?scale[i]:1);
}
static void rotate_heads(float *q,unsigned dim,unsigned pos){
    if(!pos)return;
    unsigned n=dim==512?64:128;
    double step=dim==512?0.9474635256553754:0.9305720409296990;
    double angle=(double)pos;
    for(unsigned j=0;j<n;j++,angle*=step){
        double x=angle-6.283185307179586*(int)(angle*.15915494309189534+.5);
        double sign=1;
        if(x>1.5707963267948966){x=3.141592653589793-x;sign=-1;}
        if(x< -1.5707963267948966){x=-3.141592653589793-x;sign=-1;}
        double t=x*x;
        float sn=x*(1-t*(.16666666667-t*(.00833333333-t*(.000198412698-t*(.00000275573-t*.00000002505)))));
        float cs=sign*(1-t*(.5-t*(.04166666667-t*(.00138888889-t*(.00002480159-t*(.00000027557-t*.000000002087))))));
        float a=q[j],b=q[dim/2+j];
        q[j]=cs*a-sn*b;q[dim/2+j]=cs*b+sn*a;
    }
}
// Q6_K tiles hold 256 six-bit entries, 16 signed subscales and a half scale.
static inline void q6_row(const uint8_t *w,float *y,unsigned n){
    for(unsigned i=0;i<n;i+=256,w+=210){
        float d=f16(w+208);
        for(unsigned j=0;j<16;j++){
            const uint8_t *lo=w+(j/8)*64+(j%4)*16;
            const uint8_t *hi=w+128+(j/8)*32+(j%2)*16;
            float scale=d*(int8_t)w[192+j];
            for(unsigned k=0;k<16;k++){
                unsigned a=(lo[k]>>((j&4)?4:0))&15,b=(hi[k]>>(j&6))&3;
                y[i+16*j+k]=((int)(a+16*b)-32)*scale;
            }
        }
    }
}
static inline I4 prod(I8 a,I8 b){
    typedef int16_t S4 __attribute__((vector_size(8)));
    S4 al=__builtin_shufflevector(a,a,0,1,2,3),ah=__builtin_shufflevector(a,a,4,5,6,7);
    S4 bl=__builtin_shufflevector(b,b,0,1,2,3),bh=__builtin_shufflevector(b,b,4,5,6,7);
    return __builtin_convertvector(al,I4)*__builtin_convertvector(bl,I4)
         + __builtin_convertvector(ah,I4)*__builtin_convertvector(bh,I4);
}
static inline I8 widen(B8 x){return __builtin_convertvector(x,I8);}
static inline I8 unpack_lo(B8 x){return widen(x&15)-8;}
static inline I8 unpack_hi(B8 x){return widen(x>>4)-8;}
enum { G_WIDTH=2560, G_FF=10240, G_PLE=10752 };
typedef struct { I8 x[G_FF/8];float scale[G_FF/32]; } Activation;
static void quant(Activation *q,const float *x,unsigned n){
    for(unsigned j=0;j<n/32;j++,x+=32){
        float peak=1.e-20f;
        for(unsigned k=0;k<32;k++){float a=x[k]<0?-x[k]:x[k];if(a>peak)peak=a;}
        float inv=32760.f/peak;q->scale[j]=peak/32760.f;
        for(unsigned k=0;k<4;k++){
            I8 v;
            for(unsigned l=0;l<8;l++)v[l]=(int16_t)(x[8*k+l]*inv);
            q->x[j*4+k]=v;
        }
    }
}
static inline float sum4(F4 s){return (s[0]+s[1])+(s[2]+s[3]);}
static inline F4 dot32(I8 a,I8 b,I8 c,I8 d,const I8 *x){
    I4 s=(prod(a,x[0])+prod(b,x[1]))+(prod(c,x[2])+prod(d,x[3]));
    return __builtin_convertvector(s,F4);
}
#ifdef KITE_ARM_FAST
#include "arm_math.inc"
#else
static void linear(const uint8_t *w,float *y,unsigned stride,const Activation *q,
                   unsigned n,unsigned rows,unsigned batch){
    unsigned blocks=n/32;
    for(unsigned i=0;i<rows;i++){
        F4 accum[G_BATCH];
        for(unsigned h=0;h<batch;h++)accum[h]=(F4){0};
        for(unsigned j=0;j<blocks;j++,w+=18){
            float scale=f16(w);
            B8 l=*(const B8*)(w+2),r=*(const B8*)(w+10);
            I8 a=unpack_lo(l),b=unpack_lo(r),c=unpack_hi(l),d=unpack_hi(r);
            for(unsigned h=0;h<batch;h++){
                float m=scale*q[h].scale[j];
                accum[h]+=dot32(a,b,c,d,q[h].x+j*4)*m;
            }
        }
        for(unsigned h=0;h<batch;h++)y[stride*h+i]=sum4(accum[h]);
    }
}
#endif
