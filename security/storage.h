#pragma once
// Only the storage process may submit these requests. No guest pointers.
enum { FS_MOUNT=1,FS_COMMIT,FS_CREATE,FS_OPEN,FS_LOCK,FS_DONE,FS_READ,FS_WRITE,FS_FLUSH,FS_TRACE,FS_RANDOM };
typedef struct {
    U op,capacity,at,count,ok,mounted,bad,refresh,encrypted,locked,passLength;
    Byte pass[96];
    char status[128];
    Byte buffer[65536];
} StorageBus;
#define SCRATCH (UI_BASE+(64ULL<<20))
#define VAULT_MAGIC 0x3453464bu
