// Compare the freestanding bulk copy and wipe paths with libc over all
// alignments. Canaries either side of the destination are checked as well.
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define KITE_SUPERVISOR
#undef memcpy
#undef memmove
#undef memset
#define memcpy kite_copy
#define memset kite_fill
#define memmove kite_move
#include "../src/memory.c"
#undef memcpy
#undef memset
#undef memmove
int main(void){
    unsigned char x[600],y[600],from[600];
    for(size_t i=0;i<sizeof from;i++)from[i]=i*13;
    for(unsigned off=0;off<16;off++)for(unsigned other=0;other<16;other++)
    for(unsigned n=0;n<=512;n++){
        memset(x,0xa1,sizeof x);memset(y,0xa1,sizeof y);
        assert(kite_copy(x+off,from+other,n)==x+off);
        memcpy(y+off,from+other,n);
        assert(!memcmp(x,y,sizeof x));
        assert(kite_move(x+other,x+off,n)==x+other);
        memmove(y+other,y+off,n);
        assert(!memcmp(x,y,sizeof x));
        assert(kite_fill(x+off,other*103,n)==x+off);
        memset(y+off,other*103,n);
        assert(!memcmp(x,y,sizeof x));
    }
    puts("All 131328 copy, move and fill combinations matched libc.");
    return 0;
}
