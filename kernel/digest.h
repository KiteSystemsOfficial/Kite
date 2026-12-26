// Native checksums. Ordinary file inspection never launches another process.
static const U constants[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static U ror(U x,U s){return x>>s|x<<(32-s);}
static void digest(const char *str,U size,Byte *out){
    U c[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    U full=(size+72)&~63u;

    for(U base=0;base<full;base+=64){
        U w[64]={0};
        each(i,64){
            U at=base+i;
            Byte b=at<size?(Byte)str[at]:at==size?128:at>=full-4?(size*8>>((full-1-at)*8)):0;
            w[i/4]=(w[i/4]<<8)|b;
        }
        for(U i=16;i<64;i++){
            U x=w[i-15],y=w[i-2];
            w[i]=w[i-16]+(ror(x,7)^ror(x,18)^(x>>3))+w[i-7]+(ror(y,17)^ror(y,19)^(y>>10));
        }
        U r[8];each(j,8)r[j]=c[j];
        each(i,64){
            U a=r[0],b=r[1],d=r[2],e=r[4];
            U one=r[7]+(ror(e,6)^ror(e,11)^ror(e,25))+((e&r[5])^(~e&r[6]))+constants[i]+w[i];
            U two=(ror(a,2)^ror(a,13)^ror(a,22))+((a&b)^(a&d)^(b&d));
            for(int j=7;j;j--)r[j]=r[j-1];
            r[4]+=one;r[0]=one+two;
        }
        each(j,8)c[j]+=r[j];
    }
    each(i,32)out[i]=c[i/4]>>((3-i%4)*8);
}
