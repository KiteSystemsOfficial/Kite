#ifndef KITE_H
#define KITE_H
#define KITE_ARCH_NAME "ARM64"
#define KITE_GUEST_NAME "ARM64"
#define KITE_VM_FEATURE "ARM virtualisation"
#define KITE_VM_READY "ARM virtualisation and stage 2 translation are available."
#define KITE_BOOT_NAME "Kite-ARM64.bin"
#define KITE_LINUX_NAME "Image"
#include <stdint.h>
#define KFS_MAGIC 0x4B465331u
#define BASE_LESSONS 128
#define NLESSON 320
#define NFILE 12
#define NTASK 40
#define NHISTORY 48
#define KOUT 2097152
#define NQUICK 48
#define KTEXT 1024
#define KFILE 32768
typedef struct {
    char action[32], a[KTEXT+1], b[KFILE+1], c[32], clock[96];
    uint32_t now;
} Event;
typedef struct {char q[KTEXT+1],a[KTEXT+1];uint32_t tool;} Lesson;
typedef struct {char name[128],content[KFILE+1];uint32_t id;} Document;
typedef struct {char q[KTEXT+1],a[KTEXT+1],kind[32];} Turn;
typedef struct {uint32_t count;Turn turns[NHISTORY];} Thread;
#include "personal.h"
typedef struct {char title[256];uint32_t done;} Task;
typedef struct {uint32_t type,count,last;char arg[KTEXT+1];} Quick;
// Two executables and the guest share only this explicit persistent layout.
// Values 0 and 1 preserve the earlier KFS3 dismissal flag. The command
// setting belongs to the profile once accepted, independently of its value.
enum CommandDecision { COMMAND_UNDECIDED, COMMAND_DECLINED, COMMAND_ACCEPTED };
enum Preference { P_WALL,P_ACCENT,P_SIZE,P_CLOCK,P_MIN,P_AUTO,P_TIPS,P_PIN,P_NAME,P_COUNT };
#define ROOM_COUNT 4
#define NFOLDER 24
typedef struct { uint32_t id,flags,when,size;char source[400],topics[160],reference[300];uint8_t binary[KFILE]; } FileDetails;
typedef struct {
    uint32_t roomCount,roomIndex,folderCount,access;
    Thread rooms[ROOM_COUNT-1];
    char title[ROOM_COUNT][80];
    char folders[NFOLDER][128];
    FileDetails info[NFILE];
} Personal;
typedef struct {
    uint32_t magic,version,generation,serial,nlesson,nfile,ntask,pins,deadline,duration;
    uint32_t rotations[32];
    char name[96],notes[8193];
    Lesson lessons[BASE_LESSONS];
    Document files[NFILE];
    Task tasks[NTASK];
    Thread threads[5];  // terminal, browser, messages, native chat, settings
    uint32_t prefs[P_COUNT],usage[P_COUNT],last[P_COUNT];
    Quick shortcuts[NQUICK];
    uint32_t places[7],protect[7],top[3],fixed[3];
    Personal user;
    LocalProfile profile;
    // Appended to KFS3. Zero is the graphical interface on new and old disks.
    struct {uint32_t commands,commandDecision,lastReview;} ui;
    Observation older[MAX_HISTORY-N_JOURNAL];
    Lesson extended[NLESSON-BASE_LESSONS];
} Disk;
static inline Observation *historySlot(Disk *d,uint32_t i){
    return i<N_JOURNAL?d->profile.journal.items+i:d->older+(i-N_JOURNAL);
}
#ifdef __cplusplus
extern "C" {
#endif
extern Disk disk;
static inline Lesson *lessonAt(uint32_t i){
    return i<BASE_LESSONS?disk.lessons+i:disk.extended+(i-BASE_LESSONS);
}
extern Event event;
extern char frame[KOUT];
void boot(int standalone);
int dispatch(void);
const char *serial_reply(void);
const char *location(void);
#ifdef __cplusplus
}
#endif
#endif
