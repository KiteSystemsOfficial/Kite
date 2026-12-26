#pragma once
#include <stdint.h>
#include <stddef.h>
#include "layout.h"

// Text inference on a preverified, read-only E4B mapping. No file handles,
// operating system services, device access or heap allocations in this code.
#ifdef KITE_ARM_FAST
enum { G_CONTEXT=512, G_REPLY=128, G_BATCH=32, G_RAM_MB=84, G_VOCAB=262144 };
#else
enum { G_CONTEXT=512, G_REPLY=128, G_BATCH=16, G_RAM_MB=96, G_VOCAB=262144 };
#endif
typedef struct { unsigned ids[G_CONTEXT], n; } GPrompt;
typedef struct { unsigned layer, consumed, total; } GProgress;
int gemma_init(const void *data, uint64_t bytes, void *arena, size_t space);
int gemma_text(GPrompt *p, const char *s);
int gemma_turn(GPrompt *p, unsigned role, const char *text);
enum { G_USER=2364, G_MODEL=4368, G_SYSTEM=9731 };
int gemma_begin(const GPrompt *p);
int gemma_advance(GProgress *progress);  // -1 failed, 0 computing, 1 one new token, 2 finished
const char *gemma_result(void);
void gemma_cancel(void);
