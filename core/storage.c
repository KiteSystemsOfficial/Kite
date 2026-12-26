#include "kite.h"
// No C library, firmware or Linux calls. The platform supplies only event data.
#include <stddef.h>
extern void *memcpy(void *,const void *,size_t);
extern void *memset(void *,int,size_t);
static int terminated(const char*s,size_t n){while(n--)if(!*s++)return 1;return 0;}
static size_t sizeOfString(const char *s){size_t n=0;while(s[n])n++;return n;}

// KFS3 storage format used by the ARM64 desktop.
size_t k_size(void){return sizeof disk;}
static uint32_t checksum(size_t bytes){
    uint32_t v=2166136261u;
    for(size_t i=0;i<bytes;i++)v=(v^((unsigned char *)&disk)[i])*16777619u;
    return v;
}
#define CHECK(s) if(!terminated(s,sizeof(s)))return 0
int k_can_read(uint32_t bytes){
    if(bytes==offsetof(Disk,user)||bytes==offsetof(Disk,profile)||bytes==offsetof(Disk,ui))return 1;
    if(bytes>offsetof(Disk,extended))return bytes<=sizeof disk&&(bytes-offsetof(Disk,extended))%sizeof(Lesson)==0;
    return bytes>=offsetof(Disk,older)&&bytes<=offsetof(Disk,extended)&&(bytes-offsetof(Disk,older))%sizeof(Observation)==0;
}
uint32_t k_used_bytes(void){
    if(disk.nlesson>BASE_LESSONS)return offsetof(Disk,extended)+(disk.nlesson-BASE_LESSONS)*sizeof(Lesson);
    uint32_t n=disk.profile.journal.count;
    return offsetof(Disk,older)+(n>N_JOURNAL?n-N_JOURNAL:0)*sizeof(Observation);
}
uint32_t k_used_hash(void){return checksum(k_used_bytes());}
int k_restore_sized(const void *input,uint32_t hash,uint32_t bytes){
    if(!k_can_read(bytes))return 0;
    memset(&disk,0,sizeof disk);
    memcpy(&disk,input,bytes);
    if(hash!=checksum(bytes)||disk.magic!=KFS_MAGIC||disk.version!=3||disk.nfile>NFILE||disk.ntask>NTASK||disk.nlesson>NLESSON)return 0;
    if(disk.ui.commands>1||disk.ui.commandDecision>COMMAND_ACCEPTED)return 0;
    for(int j=0;j<7;++j)if(disk.places[j]>NQUICK||(disk.protect[j]&&!disk.places[j]))return 0;
    for(int j=0;j<3;++j)if(disk.top[j]>=P_COUNT)return 0;
    for(int j=0;j<NQUICK;++j){CHECK(disk.shortcuts[j].arg);if(disk.shortcuts[j].type>8)return 0;}
    if(disk.prefs[P_WALL]>2||disk.prefs[P_SIZE]>2||disk.prefs[P_CLOCK]>1||disk.prefs[P_ACCENT]>3||
       disk.prefs[P_AUTO]>1||disk.prefs[P_TIPS]>1||disk.prefs[P_MIN]<1||disk.prefs[P_MIN]>180)return 0;
    for(int j=0;j<7;j++)if(disk.places[j]){
        if(!disk.shortcuts[disk.places[j]-1].type)return 0;
        for(int i=0;i<j;i++)if(disk.places[i]==disk.places[j])return 0;
    }
    if(disk.top[0]==disk.top[1]||disk.top[1]==disk.top[2]||disk.top[0]==disk.top[2])return 0;
    if(disk.profile.journal.count>MAX_HISTORY||
       ((disk.profile.journal.count>N_JOURNAL||disk.nlesson>BASE_LESSONS)&&k_used_bytes()>bytes))return 0;
    for(unsigned n=0;n<disk.profile.journal.count;n++){
        Observation *o=historySlot(&disk,n);CHECK(o->body);
        if(o->source>=H_SOURCE_COUNT)return 0;
    }
    Adaptation *learn=&disk.profile.learning;
    if(learn->preferred>N_PLAN)return 0;
    for(unsigned i=0;i<NFILE;i++){
        FileHistory *f=&disk.profile.file[i];
        CHECK(f->latest.q);CHECK(f->latest.a);CHECK(f->latest.kind);CHECK(f->restore);
    }
    for(unsigned i=0;i<N_ACT;i++){
        Activity *a=&learn->nodes[i];
        CHECK(a->part.spec);CHECK(a->sample);
        if(a->part.kind>P_TABLE)return 0;
    }
    for(unsigned i=0;i<N_PLAN;i++){
        Plan *p=&learn->plan[i];
        if(p->depth>N_REV||p->entries>N_ENTRY||p->merged>N_PLAN)return 0;
        for(unsigned k=0;k<N_ENTRY;k++){CHECK(p->record[k]);}
        for(unsigned r=0;r<p->depth;r++){
            Revision *v=&p->versions[r];
            if(!v->count||v->count>N_STEP)return 0;
            CHECK(v->name);
            for(unsigned k=0;k<v->count;k++){
                Component *c=&v->part[k];CHECK(c->spec);
                if(!c->kind||c->kind>P_TABLE||(c->kind==P_PREF&&c->target>=P_COUNT))return 0;
            }
        }
    }
    CHECK(disk.name);CHECK(disk.notes);
    Personal *u=&disk.user;
    if(u->roomCount>ROOM_COUNT||u->roomIndex>=ROOM_COUNT||u->folderCount>NFOLDER)return 0;
    if(u->roomCount&&u->roomIndex>=u->roomCount)return 0;
    for(unsigned i=0;i<ROOM_COUNT;i++){CHECK(u->title[i]);}
    for(unsigned i=0;i<NFOLDER;i++){CHECK(u->folders[i]);}
    for(unsigned i=0;i<NFILE;i++){CHECK(u->info[i].source);CHECK(u->info[i].topics);CHECK(u->info[i].reference);if(u->info[i].size>KFILE)return 0;}
    for(unsigned i=0;i<5+ROOM_COUNT-1;i++){
        Thread *t=i<5?&disk.threads[i]:&u->rooms[i-5];
        if(t->count>NHISTORY)return 0;
        for(unsigned j=0;j<t->count;j++){
            Turn *r=&t->turns[j];CHECK(r->a);CHECK(r->q);CHECK(r->kind);
        }
    }
    for(unsigned i=0;i<disk.nlesson;i++){
        CHECK(lessonAt(i)->q);CHECK(lessonAt(i)->a);if(lessonAt(i)->tool>4)return 0;
        if(lessonAt(i)->tool>4)return 0;
    }
    for(unsigned i=0;i<disk.nfile;i++){CHECK(disk.files[i].name);CHECK(disk.files[i].content);}
    for(unsigned i=0;i<disk.ntask;i++){CHECK(disk.tasks[i].title);}
    return 1;
}
int k_restore(const void *input,uint32_t hash){return k_restore_sized(input,hash,sizeof disk);}
uint32_t k_save(void *output){memcpy(output,&disk,sizeof disk);return checksum(sizeof disk);}
#define PUT(f,v) do {if(sizeOfString(v)>=sizeof(event.f))return -1;memcpy(event.f,v,sizeOfString(v)+1);} while(0)
int k_event(const char *op,const char *a,const char *b,const char *c,uint32_t now,const char *clock){
    memset(&event,0,sizeof event);PUT(action,op);PUT(a,a);PUT(b,b);PUT(c,c);
    event.now=now;PUT(clock,clock);
    return dispatch();
}
const char *k_frame(void){return frame;}
