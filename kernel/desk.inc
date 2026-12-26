static void readyShare(const char *text){
    if(!*text||len(text)>KTEXT){set(hint,"Only text or a link up to 1,024 bytes fits a message.");return;}
    if(!review(RV_SHARE,text,"Prepare this draft in Messages. Nothing will be sent.",0))return;
    changeTab(MAIL);webOrigin=MESSAGE_WEB;
    webMessage("Share",text,"Draft");
    set(webIssue,"Select the chat. Review first.");
}
static void browserTask(U task,const char *q){
    if(task==1){
        if(!unusedPath(savedName)||!store_file(savedName,pageCopy))webAnswer("Choose an unused filename in an existing Kite folder.");
        else{
            Document *d=doc();fileRow=disk.nfile-1;changedFile(d->id);touchFile(d->id);FileDetails *m=details(d->id,1);
            if(m)set(m->source,currentLink);
            char result[190]="Saved the readable text in /home/files/";cat(result,savedName);
            webAnswer(result);
        }
    }else if(task==2){
        if(!webAddress(currentLink)){webAnswer("No shareable link.");return;}
        webAnswer("Prepared a link for review in Messages.");readyShare(currentLink);
    }else if(task==3){
        webAnswer("Requested a download to Kite Files.");downloadRequest(currentLink,savedName);
    }
}
static void insertMessage(void){
    if(!fox||fox->visible!=2||thinking||webWait||!phoneMessages.count)return;
    Turn *t=&phoneMessages.turns[phoneMessages.count-1];
    if(!(eq(t->kind,"E4B")||eq(t->kind,"Draft")))return;
    char recipient[240]={0};U seq=fox->recipientSeq;
    each(i,239)recipient[i]=fox->recipient[i];recipient[239]=0;
    if(!*recipient||seq&1||seq!=fox->recipientSeq||
       (eq(t->kind,"E4B")&&!identicalURL(recipient,replyRecipient))){
        set(webIssue,"Select the original chat or request a fresh draft.");return;
    }
    char summary[410]="WhatsApp draft for ";cat(summary,recipient);
    cat(summary,". Review again in WhatsApp before sending.");
    if(!review(RV_INSERT,t->a,summary,0))return;
    if(seq!=fox->recipientSeq)return;
    each(i,240)fox->expected[i]=recipient[i];
    U i=0;while(i<1024&&t->a[i]){fox->compose[i]=t->a[i];i++;}fox->compose[i]=0;
    __atomic_store_n(&fox->insert,++insertNumber,__ATOMIC_RELEASE);
    set(webIssue,"Adding a draft. Review before sending.");
}
static void rememberExcerpt(void){
    if(habits.paused){set(webIssue,"Learning is paused.");return;}
    if(!*webExcerpt||webWait||thinking){set(webIssue,"Ask about the open text first.");return;}
    if(!review(RV_LEARN,webExcerpt,"Store this excerpt in local Learning history",0))return;
    U prev=journal.serial;
    observeText(channel==MAIL?H_MSG:H_PAGE,webExcerpt,0);
    set(webIssue,journal.serial!=prev?"Excerpt saved in Learning history.":"Skipped potentially private text.");
    redraw=1;
}
#include "browserchat.inc"
static void sidebarAsk(const char *q){
    if(thinking||webWait){set(webIssue,"Finish or stop the current reply first.");return;}
    webAction=0;
    if(eq(q,"/learn")){rememberExcerpt();return;}
    if(prefix(q,"/learn ")){
        const char *s=skip(q+7);U before=journal.serial;
        if(*webExcerpt&&find(webExcerpt,s)&&review(RV_LEARN,s,"Store this excerpt in local Learning history",1))observeText(channel==MAIL?H_MSG:H_PAGE,s,0);
        set(webIssue,before!=journal.serial?"Selection saved in Learning history.":"Choose non-sensitive quoted text.");return;
    }
    if(*q!='/'&&len(q)<=320)observeText(channel==MAIL?H_MESSAGE_QUESTION:H_PAGE_QUESTION,q,editCounts[channel]);
    editCounts[channel]=0;
    if(channel==MAIL){requestWeb(q,MESSAGE_WEB);return;}
    clearPageAction();*webIssue=0;redraw=1;
    if(browserRequest(q))return;
    const char *site=0;
    if(prefix(q,"go to "))site=skip(q+6);
    else if(prefix(q,"open "))site=skip(q+5);
    else if(prefix(q,"search for "))site=skip(q+11);
    else if(prefix(q,"find "))site=skip(q+5);
    else if(prefix(q,"/search "))site=skip(q+8);
    else if(prefix(q,"visit "))site=skip(q+6);
    else if(webAddress(q))site=q;
    if(site){requestWeb(site,SEARCH_WEB);return;}
    char original[321];
    if(len(q)<=320){
        set(original,q);
        U n=len(original);
        if(n&&original[n-1]=='?'){original[n-1]=0;trim(original);}
        const char *action=plainRequest(original);
        if((prefix(action,"share ")||prefix(action,"send "))&&has_any(action,"this|page|link"))webAction=2;
        int download=prefix(action,"download ")||prefix(action,"/download ");
        if(download||prefix(action,"/save ")||prefix(action,"save ")){
            if(!pageDestination(action,download)){set(webIssue,"Use a new name in a Kite folder.");return;}
            webAction=download?3:1;
        }
    }
    askBrowser(q,READ_WEB);
}
static void fileAction(const char *cmd,const char *arg){
    char a[400]="";const char *b="";
    if(prefix(cmd,"/mkdir ")){post(cmd,createFolder(arg)?"Folder created.":"Folder could not be created.","Files");return;}
    if(prefix(cmd,"/rmdir ")){post(cmd,removeFolder(arg)?"Folder removed.":"Only empty folders can be removed.","Files");return;}
    if(prefix(cmd,"/share ")){
        Document *d=&disk.files[file_index(arg)];FileDetails *m=details(d->id,1);
        if(m&&*m->source)readyShare(m->source);else if(m&&m->flags&F_BINARY)post(cmd,"This binary has no shareable link.","Files");
        else readyShare(d->content);
        return;
    }
    if(prefix(cmd,"/run ")){
        Document *d=&disk.files[file_index(arg)];
        if(prefix(d->content,"/run ")||!offer(d->content)){post(cmd,"A .kite file must hold one supported command.","Files");return;}
        char info[300]="Review the command from this file\n";cat(info,proposal);post(cmd,info,"Review");return;
    }
    if(!splitFields(arg,a,sizeof a,&b))return;
    if(prefix(cmd,"/download ")){downloadRequest(a,b);return;}
    int i=file_index(a);if(i<0)return;
    Document *d=&disk.files[i];FileDetails *m=details(d->id,1);
    if(m)m->flags&=~F_RUN;
    if(prefix(cmd,"/move "))set(d->name,b);
    if(prefix(cmd,"/edit ")){set(d->content,b);changedFile(d->id);}
    if(prefix(cmd,"/chmod ")&&m)m->flags=(m->flags&F_BINARY)|(eq(b,"read")?F_READONLY:eq(b,"run")?F_RUN:0);
    touchFile(d->id);disk.serial++;post(cmd,"Updated Kite Files.","Files");
}
static int viewFiles(const char *cmd){
    char out[1024]="";
    if(eq(cmd,"/folders")||eq(cmd,"/ls /home/files")){
        set(out,"/home/files\n");each(j,disk.user.folderCount){cat(out,disk.user.folders[j]);cat(out,"/\n");}
    }else if(eq(cmd,"/recent")||eq(cmd,"/network")||eq(cmd,"/clean")){
        reportFiles(out,sizeof out,eq(cmd,"/network")?1:eq(cmd,"/clean")?2:0);
    }else if(eq(cmd,"/help files")||eq(cmd,"/help")&&channel==FILES){
        set(out,"/mkdir trip    /folders    /recent    /network\n/write trip/list | pack tickets\n/move trip/list | Documents/trip\n/edit path | new content    /append path | text\n/chmod path | read    /chmod path | write\n/download https://example.org/ | Network/example.html\n/share path    /clean    /delete path    /rmdir folder\n/chmod demo.kite | run    /run demo.kite");
    }else return 0;
    if(channel==FILES)set(fileReply,out);else post(cmd,out,"Files");redraw=1;return 1;
}
static int advancedCommand(const char *q){
    if(viewFiles(q))return 1;
    if(prefix(q,"/write ")){
        const char *body=0;char name[128];if(!splitFields(skip(q+7),name,sizeof name,&body)||!unusedPath(name)){
            post(q,"Choose a new file name in an existing folder. Use /help files.","Files");return 1;
        }
    }
    if(*q!='/')return 0;
    static const char *verbs[]={"/mkdir ","/rmdir ","/edit ","/append ","/move ","/rename ","/copy ","/download ","/share ","/chmod ","/delete ","/run ","/set "};
    each(i,sizeof verbs/sizeof verbs[0])if(prefix(q,verbs[i])){
        char full[1100]="/do ";cat(full,q);return controlRequest(full);
    }
    return 0;
}
