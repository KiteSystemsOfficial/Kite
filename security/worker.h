#pragma once
#include "../ai/gemma/gemma.h"
#define CODE_VA (2ULL<<39)
#define DATA_VA (CODE_VA+0x20000)
#define CALL_VA (CODE_VA+0x80000)
#define STACK_END (CODE_VA+0x100000)
#define ARENA_VA (CODE_VA+0x200000)
#define MODEL_VA (1ULL<<39)
#define SEED_VA (MODEL_VA+(8ULL<<30))
enum { PROBE, INIT, TEXT, TURN, BEGIN, ADVANCE, CANCEL, VERIFY_RIGHTS };
typedef struct {
    unsigned op,role,hasText;
    int result;
    GPrompt prompt;
    GProgress progress;
    char input[4096],reply[1025];
} Exchange;
_Static_assert(sizeof(Exchange)<=8192,"IPC bound");
