// Only the submitted sidebar message enters this dispatcher. The search
// field, web excerpts and WhatsApp text have separate input paths.
enum { VIEW_NONE,VIEW_LARGER,VIEW_SMALLER,VIEW_RESET,VIEW_TABS,VIEW_FIRST,VIEW_SECOND,
       VIEW_THIRD,VIEW_NEXT,VIEW_BACK,VIEW_NEW,VIEW_EARLIER,VIEW_LATER,VIEW_DOWNLOADS };
static const char *const viewNames[]={"NONE","LARGER","SMALLER","RESET","TABS","FIRST","SECOND",
    "THIRD","NEXT","BACK","NEW","EARLIER","LATER","DOWNLOADS"};
static int readableLink(void){
    if(!fox||fox->visible!=1||fox->readySlot!=activeSite||
       (webNavigation&&webNavigation!=fox->loaded)){
        set(webIssue,"Wait for this tab to load.");return 0;
    }
    refreshLocation();
    if(!webAddress(currentLink)){set(webIssue,"Open a public page first.");return 0;}
    return 1;
}
static void copyPageLink(void){
    if(!readableLink())return;
    set(pasteText,currentLink);webAnswer("I copied the link in Kite.");
}
static void sharePage(void){
    if(!readableLink())return;
    webAnswer("The link is ready for you to review in Messages.");readyShare(currentLink);
}
static void showTabs(const char *q){
    char list[650]="";
    each(i,FOX_TABS){
        if(i)cat(list,"\n");
        cat(list,"Tab ");numcat(list,i+1);
        if(i==activeSite)cat(list," (here)");
        cat(list,"   ");cat(list,*liveTitle[i]?liveTitle[i]:(usedTabs&(1u<<i))?"Firefox on Kite":"Unused");
    }
    cat(list,"\n\nWhich tab would you like to open?");
    webMessage(q,list,"Tabs");
}
static void browserViewRequest(U op,const char *q){
    if(!fox||channel!=WEB)return;
    webFocus=2;redraw=1;
    if(op==VIEW_TABS){showTabs(q);return;}
    if(op==VIEW_DOWNLOADS){changeTab(FILES);goFolder("Downloads");return;}
    if(op==VIEW_EARLIER||op==VIEW_LATER){
        if(op==VIEW_EARLIER&&webHistory+1<browserMessages.count)webHistory++;
        else if(op==VIEW_LATER&&webHistory)webHistory--;
        else{set(webIssue,op==VIEW_EARLIER?"No earlier answer in this tab.":"This is the latest answer.");return;}
        webOffset=0;return;
    }
    if(op==VIEW_LARGER||op==VIEW_SMALLER||op==VIEW_RESET){
        if(fox->visible!=1||fox->readySlot!=activeSite||
           !foxEvent(FOX_KEY,0x10000+(op==VIEW_LARGER?'+':op==VIEW_SMALLER?'-':'0'),0)){
            set(webIssue,"Wait for this tab to load.");return;
        }
        set(webIssue,op==VIEW_LARGER?"Zoomed in.":op==VIEW_SMALLER?"Zoomed out.":"Zoom reset.");
        return;
    }
    U slot=FOX_TABS;
    if(op>=VIEW_FIRST&&op<=VIEW_THIRD)slot=op-VIEW_FIRST;
    if(op==VIEW_NEXT)slot=(activeSite+1)%FOX_TABS;
    if(op==VIEW_BACK)slot=lastTab==activeSite?(activeSite+FOX_TABS-1)%FOX_TABS:lastTab;
    if(op==VIEW_NEW){
        each(i,FOX_TABS)if(!(usedTabs&(1u<<i))){slot=i;break;}
        if(slot==FOX_TABS){webMessage(q,"All three tabs are in use. You can ask me to switch to any of them.","Browser");return;}
    }
    if(slot>=FOX_TABS)return;
    chooseSite(slot);webFocus=2;
    set(webIssue,"Tab ");numcat(webIssue,slot+1);cat(webIssue," of ");numcat(webIssue,FOX_TABS);
}
// An inferred request can only adjust the view. It has no access to
// notes, the clipboard, sharing, downloads, closing or deletion.
static void finishBrowserChoice(void){
    Thread *t=&browserMessages;
    if(!t->count||!fox||channel!=WEB)return;
    Turn *turn=t->turns+t->count-1;
    U op=0;
    for(U i=1;i<sizeof viewNames/sizeof viewNames[0];i++)if(eq(webPlan,viewNames[i]))op=i;
    if(!op||!eq(turn->q,webQuestion)){
        webAnswer("I’m not sure what you’d like me to change. Could you say it another way?");return;
    }
    // Do not let the temporary routing turn replace the previous answer.
    clear(turn,sizeof *turn);t->count--;
    browserViewRequest(op,webQuestion);
}
static const char *plainRequest(char *s){
    static const char *const polite[]={"gemma ","please ","can you ","could you ","would you ","will you ","i want you to ","can we ","lets "};
    const char *p=skip(s);
    for(U k=0;k<4;k++){
        const char *prev=p;
        each(i,sizeof polite/sizeof polite[0])if(prefix(p,polite[i])){p+=len(polite[i]);break;}
        if(prev==p)break;
    }
    U n=len(p);
    if(n>7&&eq(p+n-7," please"))s[(p-s)+n-7]=0;
    n=len(p);if(n>7&&eq(p+n-7," for me"))s[(p-s)+n-7]=0;
    return p;
}
static U directView(const char *s,int picking){
    static const struct {const char *phrase;U op;} phrases[]={
        {"zoom in",VIEW_LARGER},{"zoom out",VIEW_SMALLER},{"reset zoom",VIEW_RESET},
        {"reset the zoom",VIEW_RESET},{"normal size",VIEW_RESET},{"zoom to 100",VIEW_RESET},
        {"make this bigger",VIEW_LARGER},{"make the text bigger",VIEW_LARGER},
        {"make this smaller",VIEW_SMALLER},{"make the text smaller",VIEW_SMALLER},
        {"what tabs are open",VIEW_TABS},{"which tabs are open",VIEW_TABS},{"list tabs",VIEW_TABS},
        {"show my tabs",VIEW_TABS},{"show tabs",VIEW_TABS},{"list my tabs",VIEW_TABS},
        {"open files",VIEW_DOWNLOADS},{"show me my downloads",VIEW_DOWNLOADS},{"show my downloads",VIEW_DOWNLOADS},{"show downloads",VIEW_DOWNLOADS},
        {"open downloads",VIEW_DOWNLOADS},{"open my downloads",VIEW_DOWNLOADS},{"open the downloads folder",VIEW_DOWNLOADS},
        {"earlier answer",VIEW_EARLIER},{"previous answer",VIEW_EARLIER},{"show the previous answer",VIEW_EARLIER},
        {"show me the previous answer",VIEW_EARLIER},{"go back one answer",VIEW_EARLIER},
        {"later answer",VIEW_LATER},{"next answer",VIEW_LATER},{"show the next answer",VIEW_LATER},
        {"show me the next answer",VIEW_LATER}
    };
    each(i,sizeof phrases/sizeof phrases[0])if(eq(s,phrases[i].phrase))return phrases[i].op;
    static const char *const verbs[]={"open ","switch to ","go to ","take me to ","go back to ","switch back to ","show me ","move to ","use "};
    each(i,sizeof verbs/sizeof verbs[0])if(prefix(s,verbs[i])){s+=len(verbs[i]);break;}
    if(prefix(s,"the "))s+=4;
    if(eq(s,"new tab")||eq(s,"a new tab")||eq(s,"another tab"))return VIEW_NEW;
    if(eq(s,"next tab"))return VIEW_NEXT;
    if(eq(s,"previous tab")||eq(s,"last tab")||eq(s,"other tab"))return VIEW_BACK;
    if(eq(s,"tab 1")||eq(s,"tab one")||eq(s,"first tab")||(picking&&(eq(s,"1")||eq(s,"first")||eq(s,"first one")||eq(s,"one"))))return VIEW_FIRST;
    if(eq(s,"tab 2")||eq(s,"tab two")||eq(s,"second tab")||(picking&&(eq(s,"2")||eq(s,"second")||eq(s,"second one")||eq(s,"two"))))return VIEW_SECOND;
    if(eq(s,"tab 3")||eq(s,"tab three")||eq(s,"third tab")||(picking&&(eq(s,"3")||eq(s,"third")||eq(s,"third one")||eq(s,"three"))))return VIEW_THIRD;
    return VIEW_NONE;
}
// Keep the spelling and case of a supplied filename. Never shorten it to
// fit an existing file or use an entire sentence as an implicit filename.
static int pageDestination(const char *action,int download){
    const char *part=skip(find(action," ")+1);
    static const char *const names[]={"the readable text","this page as text","this page","the page","the text","page text","page","this","it","text"};
    int named=0;
    each(i,sizeof names/sizeof names[0]){
        U n=len(names[i]);
        if(prefix(part,names[i])&&(!part[n]||white(part[n]))){
            part=skip(part+n);named=1;break;
        }
    }
    if(prefix(part,"as ")||prefix(part,"to ")||prefix(part,"in "))part=skip(part+3);
    else if(named&&*part)return 0;
    else if(!named&&*action!='/'&&!find(part,".")&&!find(part,"/")&&folderIndex(part)<0)return 0;
    if(prefix(part,"/home/files/"))part+=12;
    if(!*part)part="Downloads";
    if(len(part)>=sizeof savedName)return 0;
    set(savedName,part);
    if(folderIndex(savedName)>=0){
        const char *suffix=download?"/page.html":"/page.txt";
        if(len(savedName)+len(suffix)>=sizeof savedName)return 0;
        cat(savedName,suffix);
    }
    return unusedPath(savedName);
}
static int browserRequest(const char *q){
    if(channel!=WEB||!fox||*q=='/'||len(q)>320)return 0;
    char words[324];normalize(q,words,sizeof words);
    const char *s=plainRequest(words);
    Thread *t=&browserMessages;
    Turn *last=t->count?t->turns+t->count-1:0;
    // Destructive requests must come directly from this user. Confirm
    // conversationally in the same tab and never infer confirmation.
    if(last&&(eq(last->kind,"Clear?")||eq(last->kind,"Close?"))){
        int closing=eq(last->kind,"Close?");set(last->kind,"Browser");
        if(eq(s,"yes")||eq(s,"yes do it")||eq(s,"confirm")){
            if(closing){
                if(running==3&&service(1)){
                    resetSites();clear(&browserMessages,sizeof browserMessages);clear(&phoneMessages,sizeof phoneMessages);
                    clear(webLinks,sizeof webLinks);clear(pageCopy,sizeof pageCopy);
                    *currentLink=*chatDraft=*webSource=*webExcerpt=*suggested=*drafts[MAIL]=0;
                    autoDraft=latestMessage=webWait=webAction=webHistory=webOffset=caret[MAIL]=0;
                    changeTab(HOME);set(hint,"Firefox closed.");
                }else set(webIssue,"Firefox is already closed.");
            }else{
                clear(t,sizeof *t);clear(webLinks,sizeof webLinks);
                *suggested=*webSource=*webExcerpt=*previousURL=*webTopic=*webPlan=*contextURL=0;
                webHistory=webOffset=0;set(webIssue,"Cleared this tab’s conversation.");
            }
            return 1;
        }
        if(eq(s,"no")||eq(s,"cancel")||eq(s,"never mind")){webAnswer("Nothing changed.");return 1;}
    }
    if(eq(s,"clear this chat")||eq(s,"clear chat")||eq(s,"clear the conversation")||eq(s,"clear this conversation")||eq(s,"clear conversation")){
        webMessage(q,"Clear the conversation in this tab? Reply yes to clear it or no to keep it.","Clear?");return 1;
    }
    if(eq(s,"close firefox")||eq(s,"quit firefox")||eq(s,"close the browser")||eq(s,"close browser")){
        webMessage(q,"Close Firefox? This ends all three tabs and the WhatsApp session. Reply yes or no.","Close?");return 1;
    }
    U op=directView(s,last&&eq(last->kind,"Tabs"));
    if(op){browserViewRequest(op,q);return 1;}
    if(eq(s,"copy the page link")||eq(s,"copy link")||eq(s,"copy the url")||eq(s,"copy the link")||eq(s,"copy this link")||
       eq(s,"copy this pages link")||eq(s,"copy the page address")||eq(s,"copy this url")){
        if(!readableLink())return 1;
        webMessage(q,"","Browser");copyPageLink();return 1;
    }
    if(eq(s,"save the link in notes")||eq(s,"save the link to notes")||eq(s,"save this link in notes")||eq(s,"keep in notes")||eq(s,"save this link to notes")||eq(s,"save this page to notes")||
       eq(s,"add this link to notes")||eq(s,"add this page to notes")||eq(s,"keep this page in notes")){
        if(!readableLink())return 1;
        if(!review(RV_NOTE,q,currentLink,0))return 1;
        if(len(currentLink)+len(disk.notes)+2>=sizeof disk.notes){set(webIssue,"Notes is full.");return 1;}
        if(*disk.notes)cat(disk.notes,"\n");cat(disk.notes,currentLink);disk.generation++;
        webMessage(q,"I added the link to Notes.","Browser");return 1;
    }
    if(eq(s,"share this page")||eq(s,"share this link")||eq(s,"share link")||eq(s,"share the link")||
       eq(s,"share this")||eq(s,"share this page in messages")){
        if(!readableLink())return 1;
        webMessage(q,"","Browser");sharePage();return 1;
    }
    if(eq(s,"learn this excerpt")||eq(s,"remember this excerpt")){rememberExcerpt();return 1;}
    if(e4bReady&&has_any(s,"zoom|larger|smaller|bigger|magnify|enlarge|shrink|tab|tabs|downloads folder|earlier answer|later answer|last answer|previous response|next response")&&
       !has_any(s,"not|dont|never|no|without|how|explain|why|where|when|search|look up|what is|what does|article|summarise|summarize|save|copy|send|share")){
        webMode=CONTROL_WEB;requestWeb(q,ROUTE_WEB);return 1;
    }
    return 0;
}
