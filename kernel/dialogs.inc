// Graphical controls have their own fields. Nothing typed into a field is
// re-submitted to the command parser as a new operation.
enum { D_ACTIONS=1,D_BUILD,D_FILE,D_SAVE,D_SHORTCUT,D_PREF,D_COMMANDS,D_PAGE_REVIEW,D_CLEAR_LEARNING,D_HISTORY_EDIT,D_WIRELESS,D_RADIO_BOOT,D_NETWORKS,D_JOIN };
static void clearLearning(void);
static void saveHistoryEdit(void);
static struct {
    U type,field,count,at[2],menu,item,original,revision,offset;
    char title[90],labels[2][80],text[2][KTEXT+1],issue[180],button[44],path[140];
} form;
static void closeDialog(void){forgetRadioKey();clear(&form,sizeof form);redraw=1;}
static void startDialog(U type,const char *title,const char *first,const char *second,const char *button){
    closeDialog();form.type=type;set(form.title,title);set(form.labels[0],first);set(form.labels[1],second);
    form.count=*second?2:*first?1:0;set(form.button,button);form.revision=disk.serial;
}
#include "connection_controls.inc"
static void fillForm(U k,const char *s){set(form.text[k],s);form.at[k]=len(form.text[k]);}
static int canOfferCommands(void){
    return channel==HOME&&e4bReady&&suggestCommands&&!thinking&&requestedCommands();
}
static void commandChoice(U enabled){
    int available=commandSettingVisible();
    if(available){
        // Re-enable only through the personal Settings switch.
        if(enabled&&channel!=SETTINGS)return;
    }else if(!canOfferCommands()){closeDialog();suggestCommands=0;return;}
    disk.ui.commandDecision=(available||enabled)?COMMAND_ACCEPTED:COMMAND_DECLINED;
    disk.ui.commands=enabled;suggestCommands=0;disk.generation++;
    closeDialog();set(hint,enabled?"Command input enabled. Your permissions are unchanged.":"Graphical input only.");
}
static void offerCommands(void){
    if(!disk.ui.commands&&!canOfferCommands())return;
    startDialog(D_COMMANDS,disk.ui.commands?"Command input":"Gemma's suggestion","","",disk.ui.commands?"Turn off":"Enable commands");
}
static void designDialog(void){startDialog(D_BUILD,"Design a tool","What would help you?","","Preview");}
static void askToAct(const char *q,U design){
    if(!e4bReady||thinking||webWait){
        set(hint,!e4bReady?"Gemma is offline. You can still use the controls.":"Finish the current reply first.");redraw=1;return;
    }
    char request[1080];set(request,design?"/make ":"/do ");cat(request,q);
    if(channel!=HOME)changeTab(HOME);
    *proposal=0;previewBuilt=0;popup=picker=0;
    post(q,design?"Designing a tool…":"Preparing a preview…","LLM:E4B");
    startReply(HOME,request);
}
static void personalise(void){
    char records[610];
    popup=picker=0;redraw=1;
    if(!e4bReady||thinking||webWait||habits.paused||!evidence(records,sizeof records)){
        set(hint,!e4bReady?"Gemma is offline.":habits.paused?"Learning is paused.":thinking||webWait?"Finish the current reply first.":"Use a tool or ask a question first. Gemma uses recent activity for ideas.");return;
    }
    *proposal=0;previewBuilt=0;suggestCommands=0;
    post("Suggest a tool for how I work","Looking at recent activity…","LLM:E4B");startReply(HOME,"/adapt");
}
static void openActions(void){
    startDialog(D_ACTIONS,"Actions","","","");
}
static void fileDialog(U menu,U op,Document *d){
    static const char *labels[]={"","Edit text","Rename","Move","Copy","Permissions","Prepare to share","Move to Trash","Delete permanently"};
    if(menu==1){
        startDialog(D_FILE,op?"New folder":"New file",op?"Folder name":"File name",op?"":"Text", "Create");
        fillForm(0,currentFolder);
    }else if(menu==4){
        startDialog(D_FILE,"Download to Files","Web address","Save as","Download");
        fillForm(0,"https://");fillForm(1,"Downloads/");
    }else if(menu==3&&op&&op<=8&&d){
        if(op==1&&(len(d->content)>KTEXT||find(d->content,"\n"))){set(fileUI,"Choose a single line of up to 1,024 characters to edit here.");return;}
        startDialog(D_FILE,labels[op],op==1?"Text":op<5?"New path":op==5?"Access level":"","",op==6?"Prepare":op==7?"Move":op==8?"Delete":"Save");
        form.original=d->id;set(form.path,d->name);
        if(op==1)fillForm(0,d->content);
        if(op>1&&op<5)fillForm(0,d->name);
        if(op==5)fillForm(0,accessMode(d->id)&F_READONLY?"read":accessMode(d->id)&F_RUN?"run":"write");
    }else return;
    form.menu=menu;form.item=op;
}
static void submitFileForm(void){
    U op=form.item,menu=form.menu;
    char *a=form.text[0],*b=form.text[1],line[220]="";
    Document *d=fileById(form.original);
    if(disk.serial!=form.revision||(menu==3&&(!d||!eq(d->name,form.path)))){
        set(form.issue,"The file changed. Close this panel and try again.");return;
    }
    if(menu==1&&!op){
        if(!unusedPath(a)||disk.nfile>=NFILE||!store_file(a,b)){
            set(form.issue,"Choose an unused name in an existing folder with space.");return;
        }
        U id=doc()->id;changedFile(id);touchFile(id);revealFile(id);observeText(H_FILE,"Created a document",0);closeDialog();set(fileUI,"File created.");return;
    }
    if(menu==3&&op==1){
        if(!editableFile(file_index(d->name))){set(form.issue,"This file cannot be edited.");return;}
        set(d->content,a);changedFile(d->id);touchFile(d->id);disk.serial++;disk.generation++;
        observeText(H_FILE,"Edited a document",0);closeDialog();set(fileUI,"Text updated.");return;
    }
    if(len(a)+len(b)+len(form.path)>182||find(a,"|")||find(b,"|")){
        set(form.issue,"Choose a shorter name without a vertical bar.");return;
    }
    if(menu==1){set(line,"/mkdir ");cat(line,a);}
    else if(menu==4){set(line,"/download ");cat(line,a);cat(line," | ");cat(line,b);}
    else{
        static const char *const ops[]={"","","/rename ","/move ","/copy ","/chmod ","/share ","/move ","/delete "};
        set(line,ops[op]);cat(line,d->name);
        if(op<=5){cat(line," | ");cat(line,a);}
        if(op==7){cat(line," | Trash/");cat(line,shortName(d->name));}
    }
    if(!allowedAction(line)){set(form.issue,"Check the path, access level and available space.");return;}
    closeDialog();changeTab(HOME);offer(line);
    char description[440];actionDescription(description,sizeof description,line);
    post("Files",description,"Review");
}
static void confirmForm(void){
    U type=form.type;redraw=1;
    if(type==D_WIRELESS||type==D_NETWORKS||type==D_JOIN)return;
    if(type==D_COMMANDS){commandChoice(!disk.ui.commands);return;}
    if(type==D_CLEAR_LEARNING){clearLearning();closeDialog();return;}
    if(type==D_FILE){submitFileForm();return;}
    if(!form.count)return;
    each(i,form.count)if(!*skip(form.text[i])){form.field=i;set(form.issue,"Fill in this field first.");return;}
    if(type==D_HISTORY_EDIT){saveHistoryEdit();return;}
    if(type==D_PAGE_REVIEW){
        U op=form.item;
        if(!pageProposal||op!=pageProposal||channel!=WEB||!identicalURL(currentLink,pageURL)){
            set(form.issue,"This page has changed. Ask again.");return;
        }
        char value[320];set(value,skip(form.text[0]));trim(value);
        if(len(form.text[0])>=sizeof value){set(form.issue,"Please shorten the text.");return;}
        if(op==PAGE_NOTE||op==PAGE_TASK){
            if(op==PAGE_NOTE){
                if(len(value)+len(disk.notes)+2>sizeof disk.notes){set(form.issue,"Notes is full.");return;}
                if(*disk.notes)cat(disk.notes,"\n");cat(disk.notes,value);
            }else if(len(value)>=sizeof disk.tasks[0].title||!add_task(value)){set(form.issue,"Check the task length and available space.");return;}
            observeText(H_ACTION,op==PAGE_NOTE?"Saved a page note":"Created a task from a page",0);
            observeQuick(op==PAGE_NOTE?NOTES:TASKS,"");
            disk.generation++;webAnswer(op==PAGE_NOTE?"Added to Notes.":"Added to Tasks.");
        }else if(op==PAGE_SEARCH)requestWeb(value,SEARCH_WEB);
        clearPageAction();closeDialog();return;
    }
    if(type==D_SAVE){
        if(channel!=WEB||!pageProposal||pageProposal!=(form.item?PAGE_DOWNLOAD:PAGE_TEXT)||!identicalURL(currentLink,pageURL)){
            set(form.issue,"This page has changed. Ask again.");return;
        }
        if(!unusedPath(form.text[0])||len(form.text[0])>=sizeof savedName){set(form.issue,"Choose an unused name in an existing folder.");return;}
        if(webWait||thinking||!fox){set(form.issue,"Wait for Firefox to finish the current request.");return;}
        set(savedName,form.text[0]);webAction=form.item?3:1;clearPageAction();closeDialog();
        observeText(H_ACTION,webAction==3?"Download a page":"Save page text",0);
        requestWeb(webAction==3?"Download this page":"Save the readable text",READ_WEB);return;
    }
    char text[KTEXT+1];set(text,skip(form.text[0]));trim(text);
    if(*text=='/'){set(form.issue,"Describe what you want in words.");return;}
    if(!e4bReady||thinking||webWait){set(form.issue,!e4bReady?"Gemma is offline.":"Finish the current reply first.");return;}
    observeText(H_ACTION,text,0);
    closeDialog();askToAct(text,type==D_BUILD);
}
static void formInput(int k){
    redraw=1;
    if(form.type==D_WIRELESS||form.type==D_NETWORKS||form.type==D_JOIN){connectionKey(k);return;}
    if(k==27){closeDialog();return;}
    if(k==13||k==9){
        if(form.field+1<form.count||k==9){if(form.count)form.field=(form.field+1)%form.count;}
        else confirmForm();
        return;
    }
    if(!form.count)return;
    char *s=form.text[form.field];U *at=form.at+form.field,n=len(s);
    if(k==21&&form.type==D_HISTORY_EDIT)fillForm(0,"");
    else if(k==LEFT&&*at)(*at)--;else if(k==RIGHT&&*at<n)(*at)++;
    else if(k==HOMEKEY)*at=0;else if(k==ENDKEY)*at=n;
    else if((k==8&&*at)||(k==DELETEKEY&&*at<n)){
        if(k==8)(*at)--;
        for(U i=*at;i<n;i++)s[i]=s[i+1];
    }else if(k>=32&&k<127&&n<KTEXT){
        for(U i=n+1;i>*at;i--)s[i]=s[i-1];
        s[(*at)++]=k;
    }
    *form.issue=0;
}

// Re-use the one Gemma engine during idle time. Foreground input always
// wins. Only a validated design is presented in chat. It requires Save tool.
static U idleInference,idleSince,idleAttempt;
static void stopIdle(void){
    idleSince=age;
    if(idleInference){gemma_cancel();idleInference=0;}
}
static void dropIdea(void){stopIdle();}
static int idleDesign(void){
    if(!e4bReady||channel!=HOME||popup||form.type||chatPicker||picker||webWait||thinking||
       (running&&running!=3)||habits.paused||*draft||doc()||*proposal||suggestCommands||previewBuilt||scroll||
       freePlan()<0||countTimers(currentTime)){
        stopIdle();return 0;
    }
    if(!idleInference){
        // Use new activity as a sampling interval, never to infer expertise.
        if(age-idleSince<45||age-idleAttempt<120||journal.serial-disk.ui.lastReview<6)return 0;
        idleAttempt=age;
        char data[610];
        if(evidence(data,sizeof data)<3&&(!journal.count||journal.items[0].count<3))return 0;
        GPrompt p={0};
        if(!adaptationPrompt(&p)||!gemma_begin(&p))return 0;
        idleInference=1;
    }
    GProgress step={0};
    int status=gemma_advance(&step);
    if(status<0||status==2){
        idleInference=0;
        if(status==2){
            char pendingIdea[720];set(pendingIdea,skip(gemma_result()));tidySuggestion(pendingIdea);
            const char *a=find(pendingIdea,"|");Revision tested;
            if(a&&(prefix(pendingIdea,"GUI ")||prefix(pendingIdea,"EXPERT "))&&compilePlan(skip(a+1),&tested)){
                post("","","Tool preview");
                adaptationResult(thread()->turns+thread()->count-1,pendingIdea);
                scrollFile=0;
            }
        }
        disk.ui.lastReview=journal.serial;disk.generation++;redraw=1;
    }
    return 1;
}
// A learned shortcut may be created while a popup is open. Announce it
// once in the conversation when the user returns, never over the composer.
static void announcePlan(void){
    if(!noticePlan||channel!=HOME||thinking||webWait||form.type||popup||picker||chatPicker||
       *draft||scroll||*proposal||suggestCommands||previewBuilt)return;
    U id=noticePlan-1;noticePlan=0;
    if(id>=N_PLAN||!habits.plan[id].depth||habits.plan[id].hidden)return;
    char line[240]="";set(line,wasUpdated?"I updated ":"I created ");
    cat(line,habits.plan[id].versions[0].name);cat(line," based on how you work. You’ll find it in For you.");
    post("",line,"Tool ready");scrollFile=0;
}
