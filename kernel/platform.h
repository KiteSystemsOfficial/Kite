#ifndef KITE_PLATFORM
#define KITE_PLATFORM
#include <stdint.h>
typedef uint64_t N;
typedef uint32_t U;
typedef uint16_t S;
typedef uint8_t Byte;
// All addresses in the handover record are physical. No firmware callbacks.
typedef struct {
    U *fb,width,height,pitch,bgr;
    N map,bytes,stride,stack,tscPerSec;
    U vm;
    N archive;
    // E4B physical 64 MiB fragments and a dedicated inference arena.
    N gemma[77],arena;
    U gemmaStatus,testBrowser;
    N firefox;
    N reserved[6];
} Platform;
#endif
