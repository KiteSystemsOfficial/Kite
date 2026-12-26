// Local suggestions are bounded by NHISTORY. Only search terms go to
// DuckDuckGo. Never append lessons, page excerpts or learning history.
static U displayTab,activeSite,seenLocation;
static char liveTitle[FOX_TABS][160];
static U webSerial,webRequest,webNavigation,webTries,webAuto,webFollowing,webAction;
static char actionLink[1024];
static char currentLink[1024],chosenSite[1024],webLinks[NHISTORY][1024],chatDraft[1025],savedName[128];
static char replyRecipient[240];
static U insertNumber,seenInsert,autoDraft,latestMessage;
static N checkMessageAt;
static void browserTask(U task,const char *q);
static N webDue,webLimit;
static char webIssue[160],webQuestion[KTEXT+1],pageCopy[32768],recommendation[KTEXT+1];
#include "../security/review.h"
static void rankSearches(const char *match){
    *recommendation=0;Thread *list=&disk.threads[WEB];
    Features query;features(match,&query);
    U high=0;
    each(i,list->count){
        Turn *q=&list->turns[i];
        if(!*q->q||!eq(q->kind,"Search")||eq(q->q,match))continue;
        Features candidate;features(q->q,&candidate);
        U similarity=common(&candidate,&query);
        if(*match&&!similarity&&!find(q->q,match))continue;
        U score=1+i+similarity*110+(prefix(q->q,match)?60:0);
        each(j,list->count)if(eq(list->turns[j].q,q->q))score+=50;
        if(score>high){high=score;set(recommendation,q->q);}
    }
}
static void saveSearch(const char *q){
    if(disk.profile.learning.paused||privateText(q))return;
    say("");tag("Search");save_turn(&disk.threads[WEB],q);disk.generation++;
    rankSearches("");
}
static void webMessage(const char *q,const char *s,const char *label){
    if(webOrigin!=MESSAGE_WEB){
        if(webThread.count>=NHISTORY)move_left(webLinks[0],webLinks[1],(NHISTORY-1)*1024);
        *webLinks[webThread.count>=NHISTORY?NHISTORY-1:webThread.count]=0;
    }
    say(s);tag(label);save_turn(&webThread,q);
    webHistory=webOffset=0;redraw=1;
}
static void webAnswer(const char *s){
    if(webThread.count){Turn *t=&webThread.turns[webThread.count-1];set(t->a,s);set(t->kind,"Kite");}
    webWait=webAction=0;redraw=1;
}
static void webGenerate(void){
    webWait=0;*suggested=0;
    if(!e4bReady){webAnswer("Gemma is unavailable on this boot.");return;}
    if(thinking){webAnswer("Gemma is finishing a reply. Ask again when it is ready.");return;}
    set(webThread.turns[webThread.count-1].kind,"LLM:E4B");
    startReply(WEB,webQuestion);
}
static int makeSearch(char *out,U cap,const char *q){
    const char hex[]="0123456789ABCDEF";
    copy(out,cap,"https://duckduckgo.com/?q=");
    U i=len(out);
    while(*q){
        Byte c=*q++;
        if(i+4>=cap)return 0;
        if(alpha(c)||digit(c)||c=='-'||c=='.'||c=='_'||c=='~')out[i++]=c;
        else if(c==' ')out[i++]='+';
        else{out[i++]='%';out[i++]=hex[c>>4];out[i++]=hex[c&15];}
    }
    out[i]=0;return 1;
}
static int queueBrowserPage(const char *dest){
    if(!fox||len(dest)>=sizeof fox->address)return 0;
    U n=len(dest);
    each(i,n+1)fox->address[i]=dest[i];
    fox->navSlot=activeSite;
    webNavigation=++webSerial;
    if(!foxEvent(FOX_GOTO,webNavigation,0))return 0;
    return 1;
}
static int navigateWeb(const char *dest){
    return webAddress(dest)&&queueBrowserPage(dest);
}
static int publicTopic(const char *q){
    return len(q)<=320&&!privateText(q)&&!find(q,"\n")&&!find(q,"\r")&&
        !has_any(q,"my|our|mine|myself|personally|offline|no web|don't search|do not search|local only|without searching");
}
// The routing prompt contains no page data. A search must contain a
// substantive word supplied in the current question.
static int validLookup(const char *text,const char *q){
    if(!publicTopic(text)||len(text)>150)return 0;
    int shared=0;
    while(*text){
        if(!word(*text)){
            if(*text!=' '&&*text!='-'&&*text!='\''&&*text!=','&&*text!='?')return 0;
            text++;continue;
        }
        const char *start=text;while(word(*text))text++;
        char term[48];write_n(term,sizeof term,start,text-start);
        if(len(term)>1&&!is_stop(term)&&!token("and or also instead please",term)&&token(q,term))shared=1;
    }
    return shared;
}
static void beginWeb(const char *q,U mode,Turn *reuse){
    webFocus=mode==SEARCH_WEB?1:2;redraw=1;*webIssue=0;
    if(webWait||thinking){set(webIssue,"Finish or stop the current reply.");return;}
    if(mode==SEARCH_WEB&&*q&&!eq(q,"/clear")&&len(q)<=320){
        int url=webAddress(q)||(!reuse&&find(q,".")&&!find(q," ")&&!find(q,":")&&!find(q,"?")&&alpha(q[0])&&alpha(q[len(q)-1]));
        if(!review(RV_WEB,q,url?"Visit this address in Firefox":"Send this search to DuckDuckGo",!!reuse))return;
    }
    if(mode==MESSAGE_WEB&&!eq(q,"/clear")&&webAction!=5&&
       !review(RV_MESSAGE,q,"Read up to 12 messages from the visible chat for this reply",0))return;
    if(mode==READ_WEB&&webAction&&
       !review(RV_PAGE,q,webAction==2?currentLink:savedName,webAction))return;
    clearPageAction();
    // A save/download belongs only to this explicit sidebar request.
    if(mode==SEARCH_WEB||mode==TALK_WEB||eq(q,"/clear"))webAction=0;
    if(mode==READ_WEB&&webAction)set(actionLink,currentLink);else *actionLink=0;
    if(eq(q,"/clear")){
        if(mode!=MESSAGE_WEB){clear(&disk.threads[WEB],sizeof(Thread));clear(webLinks,sizeof webLinks);}clear(&webThread,sizeof webThread);
        if(mode!=MESSAGE_WEB)*webTopic=*webPlan=*previousURL=0;
        disk.generation++;*webSource=*webQuestion=*suggested=*webExcerpt=*recommendation=0;
        set(webIssue,"Browser chat and search suggestions cleared.");return;
    }
    if(!*q)return;
    if(len(q)>320){set(webIssue,"Shorten this to 320 characters.");return;}
    char dest[1024];webAuto=webFollowing=0;*chosenSite=0;
    webOrigin=mode;set(webQuestion,q);
    if(mode==ROUTE_WEB&&webMode==CONTROL_WEB){
        *webPlan=0;webMessage(q,"Understanding your request...","Kite");webGenerate();return;
    }
    *webSource=*webExcerpt=*suggested=0;
    webNavigation=0;webRequest=webTries=0;
    if(mode==TALK_WEB){
        *contextURL=0;
        webMessage(q,"Thinking...","Kite");webGenerate();return;
    }
    if(!fox){set(webIssue,"Select Browser to start Firefox.");return;}
    if(mode==ROUTE_WEB){
        *webPlan=0;webAction=0;
        webMessage(q,"Understanding your question...","Kite");webGenerate();return;
    }
    if(mode==SEARCH_WEB){
        if(!reuse&&webAddress(q))set(dest,q);
        else if(!reuse&&find(q,".")&&!find(q," ")&&!find(q,":")&&!find(q,"?")&&alpha(q[0])&&alpha(q[len(q)-1])){
            set(dest,"https://");cat(dest,q);
        }
        else{
            if(prefix(q,"http:")||prefix(q,"https:")||find(q,"://")||prefix(q,"file:")||prefix(q,"javascript:")){
                set(webIssue,"Use a public http or https address.");return;
            }
            if(!makeSearch(dest,sizeof dest,q)){set(webIssue,"Shorten this search.");return;}
            webAuto=1;
        }
        if(!navigateWeb(dest)){set(webIssue,"Firefox is busy. Try again.");return;}
        *webExcerpt=*webSource=*suggested=0;
        set(webTopic,webAuto&&publicTopic(q)?q:"");
        if(webAuto){saveSearch(q);if(!reuse)observeText(H_SEARCH,q,0);}
        else{
            set(currentLink,dest);webMessage(q,"Opening this site. Ask about it in the conversation below.","Kite");
            set(webLinks[webThread.count-1],dest);return;
        }
    }
    const char *status=webAuto?"Finding a site with DuckDuckGo...":mode==MESSAGE_WEB?"Reading the open chat...":"Reading the open page...";
    if(reuse)set(reuse->a,status);else webMessage(q,status,"Kite");
    webWait=1;webLimit=milliseconds()+450000;webDue=0;
}
static void requestWeb(const char *q,U mode){beginWeb(q,mode,0);}
static void askBrowser(const char *q,U mode){
    // Page references and personal tasks remain on the current page.
    // Fresh address-bar searches and URLs need no extra model pass.
    int local=has_any(q,"page|article|paragraph|passage|author|highlight|selection|selected|summarise|summarize|summary|translate|explain this|explain that|previous answer|your answer|simpler|save|download|share|send|copy|note|notes|remind|reminder|task|tasks|file|files");
    int question=*webTopic||find(q,"?")||has_any(q,"what|how|when|why|who|which|where|whose|tell me about|show me");
    if(channel==WEB&&e4bReady&&fox&&!webAction&&!local&&question&&publicTopic(q)&&
       (mode==READ_WEB||(*webTopic&&!find(q,".")&&!find(q,":")))){
        if(mode==SEARCH_WEB)observeText(H_SEARCH,q,editCounts[WEB]);
        webMode=mode;requestWeb(q,ROUTE_WEB);
    }else requestWeb(q,mode);
}
static void finishBrowserChoice(void);
static void followQuestion(void){
    webWait=0;
    if(channel!=WEB||!fox||!browserMessages.count){*webPlan=0;webOrigin=READ_WEB;return;}
    if(webMode==CONTROL_WEB){webMode=webOrigin=READ_WEB;finishBrowserChoice();*webPlan=0;return;}
    Turn *turn=&browserMessages.turns[browserMessages.count-1];
    const char *answerLine=skip(webPlan);
    const char *terms=prefix(answerLine,"SEARCH ")?skip(answerLine+7):"";
    int lookup=validLookup(terms,turn->q);
    // Reuse the existing turn. A plan only supplies words for an encoded
    // search, never an executable request or a direct URL.
    webAction=0;
    beginWeb(lookup?terms:turn->q,lookup?SEARCH_WEB:webMode,turn);
    *webPlan=0;webFocus=2;
    if(*webIssue)set(turn->a,webIssue);
}
static void pickPageText(const char *q){
    const char *p=pageCopy,*hostEnd=find(p,"\n");
    if(!hostEnd)return;
    write_n(webSource,sizeof webSource,p,hostEnd-p);
    p=hostEnd+1;
    // Rank spans by overlap with the question. Preserve the title and leading
    // text on short pages. No disk attachments are read or changed here.
    if(len(p)<800){set(webExcerpt,p);return;}
    const char *e=find(p,"\n");if(e){write_n(webExcerpt,140,p,e-p);p=e+1;}
    char snippets[3][227]={{0}};U best[3]={0},line=0;
    Features query;features(q,&query);
    while(*(p=skip(p))){
        const char *s=p;
        while(*p&&*p!='\n'&&p-s<220)p++;
        if(p-s<20)continue;
        char span[226];write_n(span,sizeof span,s,p-s);
        Features f;features(span,&f);
        U score=common(&query,&f)*80+f.count+45/(++line);
        if(find(span,"https://")||find(span,"Privacy Policy"))score/=4;
        each(i,3)if(score>best[i]){
            for(U j=2;j>i;j--){best[j]=best[j-1];set(snippets[j],snippets[j-1]);}
            best[i]=score;set(snippets[i],span);break;
        }
    }
    each(i,3)if(best[i]){cat(webExcerpt,"\n");cat(webExcerpt,snippets[i]);}
}
static void refreshLocation(void){
    if(!fox||channel!=WEB||fox->visible!=1||fox->readySlot!=activeSite)return;
    U seq=__atomic_load_n(&fox->locationSeq,__ATOMIC_ACQUIRE);
    if(!seq||(seq&1)||seenLocation==seq||fox->locationSlot!=activeSite)return;
    char url[1024],title[160];
    each(i,sizeof url){url[i]=fox->liveURL[i];if(!url[i])break;}url[1023]=0;
    each(i,sizeof title){Byte c=fox->liveTitle[i];title[i]=c<32||c>126?' ':c;if(!c){title[i]=0;break;}}title[159]=0;
    if(seq!=__atomic_load_n(&fox->locationSeq,__ATOMIC_ACQUIRE))return;
    if(*url&&!webAddress(url))return;
    if(webNavigation&&webNavigation!=fox->loaded)return;
    if(!identicalURL(url,currentLink)){
        clearPageAction();
        *webExcerpt=*webSource=*suggested=0;
        if(!webWait||webOrigin==ROUTE_WEB){
            if(thinking&&originTab==WEB)cancelReply();
            if(webOrigin==ROUTE_WEB&&webWait)webAnswer("The page changed. Ask again on the new page.");
            *webTopic=*webPlan=0;
        }
        set(currentLink,url);
    }
    seenLocation=seq;set(liveTitle[activeSite],title);redraw=1;
}
static void openResult(const char *match){
    if(!webWait||!webAuto||!webThread.count||!fox)return;
    if(!review(RV_RESULT,match,"Open this search result and read it locally",0))return;
    if(!navigateWeb(match)){webAnswer("Could not open the result.");return;}
    set(currentLink,match);set(chosenSite,match);
    set(webLinks[webThread.count-1],match);
    set(webThread.turns[webThread.count-1].a,"Opening the site and checking the page for you...");
    webFollowing=1;webAuto=0;webRequest=webTries=0;webDue=milliseconds()+1700;
    clear(pageCopy,sizeof pageCopy);redraw=1;
}
static void openReviewedLink(const char *s){
    if(review(RV_LINK,s,"Open this link in Firefox",0))navigateWeb(s);
}
static void enableDrafts(void){
    if(autoDraft){autoDraft=latestMessage=0;return;}
    if(review(RV_AUTO,"Allow local suggestions while Messages is open?","Reads the visible chat every 18 seconds. Leaving Messages turns this off. Each insertion needs a separate review. Nothing is sent.",0)){
        if(!fox||!fox->recipient[0]){set(webIssue,"Open a chat before allowing automatic drafts.");return;}
        each(i,239)replyRecipient[i]=fox->recipient[i];replyRecipient[239]=0;
        autoDraft=1;latestMessage=0;checkMessageAt=0;
    }
}
static void webTick(void){
    if(pendingReview.kind)return;
    refreshLocation();
    if(fox&&channel==MAIL&&insertNumber&&fox->inserted==insertNumber&&seenInsert!=insertNumber){
        seenInsert=insertNumber;set(webIssue,fox->inputResult?"Draft added. Review in WhatsApp.":"Select a chat with an empty draft.");redraw=1;
    }
    if(channel==MAIL&&autoDraft&&!thinking&&!webWait&&fox&&fox->visible==2&&milliseconds()>checkMessageAt){
        if(*replyRecipient){
            char current[240]={0};
            each(i,239)current[i]=fox->recipient[i];current[239]=0;
            if(!identicalURL(current,replyRecipient)){
                autoDraft=0;set(webIssue,"Conversation changed. Automatic drafting stopped.");return;
            }
        }
        checkMessageAt=milliseconds()+18000;
        webAction=5;requestWeb("Draft a brief reply to the latest message.",MESSAGE_WEB);
    }
    if(fox&&(channel==WEB||channel==MAIL)&&!picker){
        if((fox->readySlot==activeSite?fox->visible:3)!=displayTab||fox->state!=foxLastState||fox->reader!=foxLastReader)redraw=1;
        else if(fox->paint!=foxLastFrame){
            if(foxLastFrame&&displayTab==(channel==MAIL?2:1))surfaceDirty=1;else
            redraw=1;
        }
    }
    if(!webWait)return;
    if(webOrigin==ROUTE_WEB){followQuestion();return;}
    N now=milliseconds();
    if(!fox||now>webLimit){webAnswer("I couldn't read that page. Once it has loaded, ask again.");return;}
    if(!fox->reader||thinking)return;
    if(webNavigation&&__atomic_load_n(&fox->loaded,__ATOMIC_ACQUIRE)!=webNavigation)return;
    if(!webDue)webDue=now+(webAuto?1750:30);
    if(now<webDue)return;
    if(!webRequest){
        fox->readSlot=activeSite;
        fox->mode=webOrigin==MESSAGE_WEB;
        webRequest=++webSerial;
        if(!foxEvent(FOX_EXTRACT,webRequest,0))webRequest=0;
        return;
    }
    if(__atomic_load_n(&fox->reply,__ATOMIC_ACQUIRE)!=webRequest)return;
    U j=0;
    while(j<sizeof pageCopy-1){Byte c=fox->text[j];if(!c)break;pageCopy[j++]=(c>=32||c==10)?c:' ';}
    pageCopy[j]=0;
    char here[1024],match[1024];
    each(k,1024){here[k]=fox->url[k];match[k]=fox->link[k];}here[1023]=match[1023]=0;
    if(webFollowing&&(!webAddress(here)||prefix(pageCopy,"duckduckgo.com\n")||prefix(pageCopy,"www.duckduckgo.com\n")))*pageCopy=0;
    if(webAuto&&!prefix(pageCopy,"www.duckduckgo.com\n")&&!prefix(pageCopy,"duckduckgo.com\n"))*pageCopy=0;
    if(webAuto&&*pageCopy){
        const char *q=find(pageCopy,"\n");
        if(!q||!prefix(q+1,webQuestion)||q[1+len(webQuestion)]!='\n')*pageCopy=0;
    }
    if(webOrigin==MESSAGE_WEB&&!prefix(pageCopy,"WhatsApp\n"))*pageCopy=0;
    if(webOrigin!=MESSAGE_WEB&&prefix(pageCopy,"WhatsApp\n"))*pageCopy=0;
    if(webOrigin==MESSAGE_WEB&&*pageCopy&&(!*match||len(match)>=sizeof replyRecipient)){
        webAnswer("Select a conversation with a visible name first.");return;
    }
    if(webAction==5&&(!*pageCopy||(fnv(pageCopy,len(pageCopy))==latestMessage&&identicalURL(match,replyRecipient)))){
        if(webThread.count)webThread.count--;
        webWait=webAction=0;redraw=1;return;
    }
    if(!*pageCopy||len(pageCopy)<(webOrigin==MESSAGE_WEB?3:35)){
        if(++webTries<(webAuto?48:webFollowing?32:6)){webDue=now+1800;webRequest=0;return;}
        webAnswer(webOrigin==MESSAGE_WEB?"Open a conversation in WhatsApp first.":"I couldn't read this page. Let it load and ask again.");webAction=0;return;
    }
    if(find(pageCopy,"verify you are human")||find(pageCopy,"not a robot")||find(pageCopy,"complete the following challenge")||find(pageCopy,"unusual traffic")||find(pageCopy,"one last step")||find(pageCopy,"solve the challenge")){
        webAnswer("The site is asking for a human check. I can't read the results yet.");return;
    }
    if(webAuto&&webAddress(match)&&prefix(match,"https://")){
        openResult(match);return;
    }
    if(webAction&&webOrigin==READ_WEB&&(!webAddress(here)||!webAddress(actionLink)||
       !identicalURL(here,actionLink)||!identicalURL(currentLink,actionLink))){
        clear(pageCopy,sizeof pageCopy);webAnswer("This page changed. Ask again on the new page.");return;
    }
    if(webOrigin==MESSAGE_WEB){
        set(replyRecipient,match);latestMessage=fnv(pageCopy,len(pageCopy));webAction=0;
    }else if(webAddress(here)){
        set(currentLink,here);set(webLinks[webThread.count-1],here);
    }
    if(webAction){browserTask(webAction,webQuestion);webAction=0;clear(pageCopy,sizeof pageCopy);return;}
    set(contextURL,webOrigin==MESSAGE_WEB?"":here);
    pickPageText(webQuestion);clear(pageCopy,sizeof pageCopy);
    if(!*webExcerpt){webAnswer("There is no readable excerpt here.");return;}
    trace("Kite / visible page excerpt received");webGenerate();
}
