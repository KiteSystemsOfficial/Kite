// A pending request confers no authority. Only the foreground GUI can
// replay one operation. The replay must consume the exact arguments.
enum { RV_WEB=1,RV_LINK,RV_RESULT,RV_DOWNLOAD,RV_WEATHER,RV_SHARE,RV_INSERT,
       RV_AUTO,RV_MESSAGE,RV_PAGE,RV_LEARN,RV_FORGET,RV_LOCAL,RV_ERASE,RV_WIFI,RV_NOTE };
typedef struct {
    U kind,tab,site,room,serial,sequence,recipient,revision,entry,parameter,origin;
    N until;
    char value[1025],other[1025],url[1024];
} Review;
static Review pendingReview;
static const Review *replaying;
static U reviewScroll,reviewMore;
enum { ASKED,ACCEPTED,REJECTED,EXPIRED,DENIED,LOCKED,UNLOCKED };
typedef struct {N at; U kind,event;} SecurityEvent;
static SecurityEvent securityLog[64];
static U securityCount;
static void recordSecurity(U kind,U outcome){
    securityLog[securityCount++%64]=(SecurityEvent){milliseconds(),kind,outcome};
}
static int review(U kind,const char *s,const char *other,U arg){
    if(!s||!other||len(s)>=sizeof pendingReview.value||len(other)>=sizeof pendingReview.other){
        recordSecurity(kind,DENIED);set(webIssue,"Too long to review.");return 0;
    }
    if(replaying){
        const Review *r=replaying;replaying=0;
        if(r->kind==kind&&arg==r->parameter&&identicalURL(s,r->value)&&identicalURL(other,r->other))return 1;
    }
    if(pendingReview.kind)return 0;
    Review *r=&pendingReview;clear(r,sizeof *r);
    r->kind=kind;r->tab=channel;r->site=activeSite;r->room=disk.user.roomIndex;
    r->serial=disk.serial;r->revision=disk.generation;r->entry=journal.serial;
    r->recipient=fox?fox->recipientSeq:0;
    r->sequence=fox?fox->locationSeq:0;r->parameter=arg;r->origin=webOrigin;
    r->until=milliseconds()+120000;
    set(r->url,currentLink);set(r->value,s);set(r->other,other);
    reviewScroll=reviewMore=0;redraw=1;
    recordSecurity(kind,ASKED);return 0;
}
static int reviewCurrent(const Review *r){
    return r->kind&&r->tab==channel&&r->site==activeSite&&r->room==disk.user.roomIndex&&
        r->serial==disk.serial&&r->revision==disk.generation&&r->entry==journal.serial&&
        milliseconds()<r->until&&(!(channel==WEB||channel==MAIL)||
        (identicalURL(r->url,currentLink)&&r->origin==webOrigin&&
         (!fox||(!(r->sequence&1)&&r->sequence==fox->locationSeq&&
            (channel!=MAIL||(!(r->recipient&1)&&r->recipient==fox->recipientSeq))))));
}
