#pragma once
// Append-only KFS extension. Programs contain data and typed references only.
// A previous volume ends just before this extension.
#define N_ACT 64
#define N_PLAN 10
#define N_STEP 4
#define N_REV 4
#define N_ENTRY 24
enum { P_DOC=5, P_READER, P_PREF, P_FORM, P_TABLE };
typedef struct {
    uint32_t kind,target;
    char spec[96];
} Component;
typedef struct {
    Component part;
    uint32_t count,last,uses,changes;
    char sample[20];
} Activity;
typedef struct {
    uint32_t number,count,evidence;
    char name[60];
    Component part[N_STEP];
} Revision;
typedef struct {
    uint32_t depth,fixed,hidden,opened,manual,merged;
    Revision versions[N_REV];
    uint32_t entries;
    char record[N_ENTRY][120];
} Plan;
typedef struct {
    uint32_t paused,sequence,published,preferred;
    Activity nodes[N_ACT];
    uint16_t edge[N_ACT][N_ACT];
    Plan plan[N_PLAN];
} Adaptation;
typedef struct {
    uint32_t id,date;
    char restore[128];
    Turn latest;
} FileHistory;
// Keep the original 96 recent records in place for older KFS3 volumes.
// Additional records use the optional end of the snapshot.
#define N_JOURNAL 96
#define MAX_HISTORY 3072
enum { H_TERMINAL,H_SEARCH,H_MSG,H_READER,H_SETTINGS,H_FILE,H_PAGE,H_ACTION,H_TOOL,H_PLAN,
       H_PAGE_QUESTION,H_MESSAGE_QUESTION,H_FLOW,H_SOURCE_COUNT };
static inline uint32_t learningLimit(uint32_t sectors){
    if(sectors<16384)return 256;
    uint32_t count=256+sectors/64;
    return count>MAX_HISTORY?MAX_HISTORY:count;
}
typedef struct {
    uint32_t number,source,count,day,edits;
    char body[512];
} Observation;
typedef struct {
    uint32_t serial,count;
    Observation items[N_JOURNAL];
} Journal;
typedef struct {
    Journal journal;
    Adaptation learning;
    FileHistory file[NFILE];
} LocalProfile;
