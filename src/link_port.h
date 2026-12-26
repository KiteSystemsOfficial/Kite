#pragma once
#include <stdint.h>
// Version 2: non-secret control metadata only. A separate, one-way UART
// transfers one short-lived answer to an approved request. Neither device
// is mapped into the browser, inference worker or profile service.
#define KW_PHYS 0x2d0000000ULL
#define KW_UI (UI_BASE+(192ULL<<20))
#define KW_ID 0x3246574bU
#define KW_UART 0x09040000ULL
#define KW_TX (KW_UI+4096ULL)
enum { KW_NONE,KW_SCAN,KW_JOIN,KW_POWER,KW_CLEAR };
enum { PATH_UNKNOWN,PATH_DOWN,PATH_WIFI,PATH_WIRED,PATH_OTHER };
enum { KW_IDLE,KW_WORK,KW_CONSENT,KW_LIST,KW_PERMISSION,KW_RADIO_OFF,
       KW_UNAVAILABLE,KW_CANCEL,KW_CHANGED,KW_CONNECTED,KW_FAILED,KW_APPROVE,
       KW_SEND,KW_ASSOCIATING,KW_POWERED,KW_UNSUPPORTED,KW_REJECTED };
enum { SEC_UNKNOWN,SEC_OPEN,SEC_TWO,SEC_THREE,SEC_MIXED,SEC_MANAGED,SEC_OWE };
enum { KW_MAX=48,KW_LIMIT=63 };
typedef struct {
    uint32_t id,request,snapshot,selection;
    uint8_t length,bytes[KW_LIMIT];
} KWSecret;
_Static_assert(sizeof(KWSecret)==80,"Wi-Fi reply size");
typedef struct {
    uint8_t length,security,bars,current,name[32];
} KWEntry;
typedef struct {
    uint32_t id,heartbeat,path,route;
    uint32_t request,action,snapshot,selection;
    uint32_t reply,status,version,count;
    KWEntry rows[KW_MAX];
    uint32_t challenge;
} KWPage;
#if defined(__cplusplus)
static_assert(sizeof(KWPage)<=4096,"Wireless control page");
#else
_Static_assert(sizeof(KWPage)<=4096,"Wireless control page");
#endif
