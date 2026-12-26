// KFS process. The only device exposed to this address space is a
// bounded request mailbox for the already identified personal disk.
#include "../kernel/platform.h"
#include "../core/kite.h"
#include "../core/strings.h"
#include "desktop.h"
#include "storage.h"
extern void *memcpy(void *,const void *,size_t);
extern void *memset(void *,int,size_t);
extern int k_can_read(U),k_restore_sized(const void*,U,U);
extern U k_used_bytes(void),k_used_hash(void);
extern void desktop_yield(void);
extern int derive(Byte*,const Byte*,U,const Byte*,Byte*),keyMatches(const Byte*,const Byte*);
extern int unseal(Byte*,U,const Byte*,const Byte*);
extern void seal(Byte*,U,Byte*,const Byte*);
static StorageBus *const store=(StorageBus*)UI_CALL;
static U encrypted,locked,hasKey,refreshCopies,mounted,latest,lastSaved,badDisk,volumeSectors;
static Byte salt[16],key[32];
enum { SECTORS=(sizeof(Disk)+511)/512, BASE_BLOCKS=4095, EXTRA_START=8193 };
_Static_assert(SECTORS<=2*BASE_BLOCKS,"snapshot geometry");
static Byte shadow[2][SECTORS*512] __attribute__((aligned(16)));
static void wipe(void *ptr,U n){volatile Byte *p=ptr;while(n--)*p++=0;}
static int randomBytes(Byte *p,U n){
    if(!n||n>64)return 0;
    store->count=n;store->op=FS_RANDOM;desktop_yield();
    if(!store->ok)return 0;
    memcpy(p,store->buffer,n);wipe(store->buffer,n);
    return 1;
}
static void trace(const char *s){set(store->status,s);store->op=FS_TRACE;desktop_yield();}
static int flushDisk(void){store->op=FS_FLUSH;desktop_yield();return store->ok;}
static int sectors(U drive,U at,U n,void *buf,int write){
    Byte *p=buf;
    while(n){
        U count=n>128?128:n;
        if(write)memcpy(store->buffer,p,count*512);
        store->op=write?FS_WRITE:FS_READ;store->at=at;store->count=count;desktop_yield();
        if(!store->ok)return 0;
        if(!write)memcpy(p,store->buffer,count*512);
        at+=count;n-=count;p+=count*512;
    }
    return 1;
}
#include "snapshots.inc"
static int unlock(void){
    if(!encrypted||!locked)return 0;
    Byte candidate[32]={0};int valid=0;
    if(hasKey){
        valid=derive(candidate,store->pass,store->passLength,salt,(Byte*)SCRATCH)&&keyMatches(key,candidate);
        wipe(candidate,sizeof candidate);
        if(valid)locked=0;
        return valid;
    }
    U first=meta[1][1]>meta[0][1],derived=0;
    for(U j=0;j<2;j++){
        U i=first^j,*h=meta[i],bytes=h[2];
        if(h[0]!=VAULT_MAGIC||!k_can_read(bytes)||h[4]!=~h[1]||h[5]!=i)continue;
        if(!derived||different(salt,(Byte*)(h+6),16)){
            memcpy(salt,h+6,16);
            derived=derive(candidate,store->pass,store->passLength,salt,(Byte*)SCRATCH);
            if(!derived)break;
        }
        if(!snapshotRange(i,0,(bytes+511)/512,shadow[i],0)){badDisk=1;continue;}
        if(!unseal(shadow[i],bytes,(const Byte*)h,candidate))continue;
        U hash=fnv((const char*)shadow[i],bytes);
        if(!k_restore_sized(shadow[i],hash,bytes)||disk.generation!=h[1])continue;
        latest=i;lastSaved=disk.generation;mounted=!badDisk;valid=1;hasKey=1;locked=0;
        memcpy(key,candidate,32);
        if(meta[1-i][0]!=VAULT_MAGIC)refreshCopies=1;
        trace("KFS / authenticated profile restored");break;
    }
    if(!valid)wipe(&disk,sizeof disk);
    wipe(shadow,sizeof shadow);wipe(candidate,sizeof candidate);return valid;
}
static int protect(void){
    if(encrypted||badDisk||!mounted||!randomBytes(salt,16)||
       !derive(key,store->pass,store->passLength,salt,(Byte*)SCRATCH))return 0;
    encrypted=hasKey=refreshCopies=1;
    commitDisk();
    if(!mounted)return 0;
    trace("KFS / both banks encrypted");return 1;
}
static volatile U firstLaunch=1;
void kite_main(void){
    while(1){
        U ok=0;
        switch(store->op){
        case FS_MOUNT:if(firstLaunch){firstLaunch=0;mountDisk();ok=1;}break;
        case FS_OPEN:ok=unlock();break;
        case FS_CREATE:ok=protect();break;
        case FS_LOCK:if(hasKey)locked=ok=1;break;
        case FS_COMMIT:
            if(!locked&&mounted){refreshCopies|=!!store->refresh;commitDisk();ok=mounted;}
            break;
        }
        store->mounted=mounted;store->bad=badDisk;store->refresh=refreshCopies;
        store->encrypted=encrypted;store->locked=locked;store->ok=ok;
        wipe(store->pass,sizeof store->pass);store->passLength=0;
        store->op=FS_DONE;desktop_yield();
    }
}
