// ARM Linux may map reserved /dev/mem as Device-nGnRnE. No unaligned
// device accesses, cache zeroing instructions or exclusive operations.
// Each published sequence counter has a single writer.
static void publish(volatile uint32_t *counter) {
    uint32_t n=__atomic_load_n(counter,__ATOMIC_RELAXED);
    __atomic_store_n(counter,n+1,__ATOMIC_RELEASE);
}
static void writeBytes(volatile void *dst,const void *src,size_t n) {
    volatile unsigned char *out=dst;
    const unsigned char *in=src;
    for(size_t j=0;j<n;j++)out[j]=in[j];
}
static void clearBytes(volatile void *dst,size_t n) {
    volatile unsigned char *out=dst;
    for(size_t j=0;j<n;j++)out[j]=0;
}
static void writeString(volatile char *out,const char *in) {
    writeBytes(out,in,strlen(in)+1);
}
static int compareString(const volatile char *a,const volatile char *b) {
    for(;;){
        unsigned char x=*a++,y=*b++;
        if(x!=y||!x)return x-y;
    }
}
static void paintFrame(const uint8_t *pixels,size_t count){
    static uint32_t last[FOX_CAPACITY];
    if(bus->paint&&!memcmp(last,pixels,count*4))return;
    memcpy(last,pixels,count*4);
    uint32_t page=(bus->page^1)&1;
    for(size_t i=0;i<count;i++)bus->pixels[page][i]=last[i];
    bus->page=page;
    publish(&bus->paint);
}
