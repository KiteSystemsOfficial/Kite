// Keep browser conversations in volatile memory only. The Linux guest never
// receives a pointer to these buffers or a copy of a different tab's draft.
typedef struct {
    Thread chat;
    char links[NHISTORY][1024],url[1024],question[1025],barText[1025],next[180],context[1024],topic[321];
    U selection,offset;
} Site;
static Site sites[FOX_TABS];
static U usedTabs=1,lastTab;
static U surfaceW=FOX_WIDTH,surfaceH=FOX_HEIGHT;
static U browserSplit(U screen){return screen-(screen>=1150?380:screen>=960?322:288);}
enum { PAGE_TOP=166, DOCK_HEIGHT=62 };
static void configureSurface(void){
    U scale=uiDensity(io.width,io.height);
    U sw=io.width/scale,sh=io.height/scale;
    // Firefox lays out the document for the full available client
    // area. The page has no fixed aspect ratio or letterbox margins.
    U x=browserSplit(sw),y=sh-PAGE_TOP-DOCK_HEIGHT;
    if(x<400||y<240||x>4096||y>4096||x*y>FOX_CAPACITY/(scale*scale)){
        x=FOX_WIDTH;y=FOX_HEIGHT;scale=1;
    }
    surfaceW=x*scale;surfaceH=y*scale;
    fox->width=surfaceW;fox->height=surfaceH;fox->scale=scale;
}
static void resetSites(void){
    clearPageAction();activeSite=seenLocation=lastTab=0;usedTabs=1;*previousURL=*contextURL=*webTopic=*webPlan=0;
    clear(sites,sizeof sites);clear(liveTitle,sizeof liveTitle);
    *browserBar=0;browserCaret=0;*drafts[WEB]=0;caret[WEB]=0;
}
static void chooseSite(U n){
    if(n>=FOX_TABS||!fox||channel!=WEB||n==activeSite)return;
    if(webWait)webAnswer("Stopped reading this tab.");
    if(thinking&&originTab==WEB)cancelReply();
    clearPageAction();
    Site *old=sites+activeSite,*next=sites+n;
    old->chat=browserMessages;old->selection=webHistory;old->offset=webOffset;
    set(old->url,currentLink);set(old->question,drafts[WEB]);set(old->barText,browserBar);
    set(old->next,suggested);set(old->context,previousURL);set(old->topic,webTopic);
    each(i,NHISTORY){set(old->links[i],webLinks[i]);set(webLinks[i],next->links[i]);}
    browserMessages=next->chat;webHistory=next->selection;webOffset=next->offset;
    set(currentLink,next->url);set(drafts[WEB],next->question);set(browserBar,next->barText);
    set(suggested,next->next);set(previousURL,next->context);set(webTopic,next->topic);*webPlan=0;
    browserCaret=len(browserBar);caret[WEB]=len(drafts[WEB]);
    *webSource=*webExcerpt=*webIssue=*contextURL=0;
    webOrigin=READ_WEB;webAction=webNavigation=webRequest=webFollowing=webAuto=0;
    seenLocation=0;lastTab=activeSite;activeSite=n;usedTabs|=1u<<n;webFocus=1;rankSearches(browserBar);
    __atomic_store_n(&fox->slot,n,__ATOMIC_RELEASE);redraw=1;
}
