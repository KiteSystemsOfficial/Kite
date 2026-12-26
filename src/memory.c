#include <stddef.h>
#include <stdint.h>
#ifdef KITE_SUPERVISOR
// The kernel has no SIMD registers. Use aligned words for the guest RAM
// sweep and context copies. Never access bytes beyond an unaligned tail.
typedef uint64_t Word __attribute__((may_alias));
#endif
void *memcpy(void *restrict dest,const void *restrict src,size_t n){
    unsigned char *d=dest; const unsigned char *s=src;
#ifdef KITE_SUPERVISOR
    if(!(((uintptr_t)d|(uintptr_t)s)&7)){
        while(n>=32){
            Word *out=(Word*)d;
            const Word *in=(const Word*)s;
            out[0]=in[0];out[1]=in[1];out[2]=in[2];out[3]=in[3];
            d+=32;s+=32;n-=32;
        }
    }
#endif
    for(size_t i=0;i<n;i++)d[i]=s[i];
    return dest;
}
void *memset(void *dest,int value,size_t n){
    unsigned char *d=dest;
#ifdef KITE_SUPERVISOR
    Word pattern=UINT64_C(0x0101010101010101)*(unsigned char)value;
    while(n&&((uintptr_t)d&7)){*d++=(unsigned char)value;n--;}
    while(n>=64){
        Word *out=(Word*)d;
        out[0]=out[1]=out[2]=out[3]=pattern;
        out[4]=out[5]=out[6]=out[7]=pattern;
        d+=64;n-=64;
    }
#endif
    for(size_t i=0;i<n;i++)d[i]=(unsigned char)value;
    return dest;
}
void *memmove(void *dest,const void *src,size_t n){
    unsigned char *d=dest; const unsigned char *s=src;
    if((uintptr_t)d<(uintptr_t)s)for(size_t i=0;i<n;i++)d[i]=s[i];
    else while(n){--n;d[n]=s[n];}
    return dest;
}
