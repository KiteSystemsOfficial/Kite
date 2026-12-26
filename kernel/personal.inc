// Persistent local tools and their editor. An update replaces only the
// layout and typed operations. Data is kept outside the revision stack.
enum { READING_WINDOW=7,TOOL_WINDOW=8,LIBRARY_WINDOW=9,HISTORY_WINDOW=10 };
static U selectedPlan,selectedStep,personalRow,historyCursor,personalFirst,personalTop;
static char historySearch[96],planText[260];
static U planIndex[N_PLAN],visiblePlans,historyIndex[MAX_HISTORY+NLESSON],visibleHistory;
// A history row points to the original observation or to the saved answer.
// Link an answer to its question without copying answer text into the journal.
// This also makes the old standalone memories searchable on their first boot.
static U joined[MAX_HISTORY],linked[NLESSON],totalHistory;
static U questionHash(const char *q){
    char key[KTEXT+4];normalize(q,key,sizeof key);return fnv(key,len(key));
}
static U historyCount(void){
    static U serial,entries,revision,lessons,ready;
    if(ready&&serial==journal.serial&&entries==journal.count&&revision==disk.serial&&lessons==disk.nlesson)return totalHistory;
    ready=1;serial=journal.serial;entries=journal.count;revision=disk.serial;lessons=disk.nlesson;
    clear(linked,sizeof linked);clear(joined,sizeof joined);
    totalHistory=journal.count+disk.nlesson;
    if(!disk.nlesson)return totalHistory;
    U keys[NLESSON];each(m,disk.nlesson)keys[m]=questionHash(lessonAt(m)->q);
    each(i,journal.count){
        Observation *o=observation(i);
        if(o->source!=H_TERMINAL)continue;
        U key=questionHash(o->body);
        each(m,disk.nlesson)if(keys[m]==key){
            int id=exact(o->body);
            if(id>=0){
                joined[i]=id+1;totalHistory--;
                if(!linked[id]||observation(linked[id]-1)->number<o->number)linked[id]=i+1;
            }
            break;
        }
    }
    return totalHistory;
}
static void compactCount(char *out,U n){
    char s[16]="";
    if(n<1000)numcat(s,n);
    else{
        U tenths=(n+50)/100;numcat(s,tenths/10);
        if(tenths%10){cat(s,".");numcat(s,tenths%10);}
        cat(s,"k");
    }
    copy(out,12,s);
}
static U rowNumber(U row){
    if(row<MAX_HISTORY)return observation(row)->number;
    U index=linked[row-MAX_HISTORY];
    return index?observation(index-1)->number:0;
}
static void indexLibrary(void){
    static char lastFilter[96];
    static U indexed,lastSerial,lastCount,lastRevision,lastLessons;
    visiblePlans=0;
    each(i,N_PLAN)if(habits.plan[i].depth&&!habits.plan[i].hidden&&!habits.plan[i].merged)planIndex[visiblePlans++]=i;
    if(windowType==HISTORY_WINDOW&&(!indexed||lastSerial!=journal.serial||lastCount!=journal.count||
       lastRevision!=disk.serial||lastLessons!=disk.nlesson||!eq(historySearch,lastFilter))){
        historyCount();
        indexed=1;lastSerial=journal.serial;lastCount=journal.count;lastRevision=disk.serial;lastLessons=disk.nlesson;set(lastFilter,historySearch);
        visibleHistory=0;
        each(i,journal.count){
            Observation *o=observation(i);
            if(joined[i]||(*historySearch&&!find(o->body,historySearch)&&!find(historySource[o->source],historySearch)))continue;
            U j=visibleHistory++;
            while(j&&rowNumber(historyIndex[j-1])<o->number){historyIndex[j]=historyIndex[j-1];j--;}
            historyIndex[j]=i;
        }
        for(U k=disk.nlesson;k;k--){
            Lesson *m=lessonAt(k-1);
            if(*historySearch&&!find(m->q,historySearch)&&!find(m->a,historySearch)&&!find("Memory",historySearch)&&
               !(m->tool&&find(tools[m->tool],historySearch)))continue;
            U row=MAX_HISTORY+k-1,when=rowNumber(row),j=visibleHistory++;
            while(j&&rowNumber(historyIndex[j-1])<when){historyIndex[j]=historyIndex[j-1];j--;}
            historyIndex[j]=row;
        }
    }
    if(historyCursor>=visibleHistory)historyCursor=0;
}
static void forgetHistoryRow(U row){
    const char *name=row<MAX_HISTORY?(row<journal.count?observation(row)->body:0):
        row-MAX_HISTORY<disk.nlesson?lessonAt(row-MAX_HISTORY)->q:0;
    if(!name||!review(RV_FORGET,name,"Remove this memory from learning and refresh both recovery copies. Chat originals remain.",row))return;
    dropIdea();
    if(row<MAX_HISTORY){if(row<journal.count)forgetEntry(observation(row)->number);}
    else if(row-MAX_HISTORY<disk.nlesson){
        U m=row-MAX_HISTORY;
        // Forget merged question variants together without touching transcripts.
        for(U i=journal.count;i;i--){
            Observation *o=observation(i-1);
            if(o->source==H_TERMINAL&&exact(o->body)==(int)m)forgetEntry(o->number);
        }
        forget(m);*notice=0;disk.generation++;
    }
    windowLine=0;indexLibrary();redraw=1;
}
// Only answers have a correction editor. Never turn browsing events, file
// operations, a truncated journal entry or a shortcut into a new lesson.
static const char *historyQuestion(U row){
    if(row>=MAX_HISTORY){
        U i=row-MAX_HISTORY;
        if(i>=disk.nlesson||lessonAt(i)->tool)return 0;
        return lessonAt(i)->q;
    }
    if(row>=journal.count)return 0;
    Observation *o=observation(row);
    if(o->source!=H_TERMINAL||privateText(o->body)||len(o->body)+1>=sizeof o->body)return 0;
    each(j,ROOM_COUNT){
        Thread *t=j?disk.user.rooms+j-1:disk.threads+HOME;
        for(U k=t->count;k;k--){
            Turn *r=t->turns+k-1;
            if(eq(r->q,o->body)&&canCorrect(r))return r->q;
        }
    }
    return 0;
}
static void beginHistoryEdit(U row){
    const char *q=historyQuestion(row);
    if(!q)return;
    startDialog(D_HISTORY_EDIT,"Learn answer","Answer","","Save answer");
    form.item=row;form.original=rowNumber(row);
    // The second buffer is a private copy of the question. It is never
    // focusable and cannot become a submitted command or a chat draft.
    set(form.text[1],q);
    if(row>=MAX_HISTORY)fillForm(0,lessonAt(row-MAX_HISTORY)->a);
}
static void saveHistoryEdit(void){
    U row=form.item;
    const char *q=historyQuestion(row);
    if(!popup||windowType!=HISTORY_WINDOW||!q||form.revision!=disk.serial||
       form.original!=rowNumber(row)||!eq(q,form.text[1])){
        set(form.issue,"This entry changed. Reopen it in History.");return;
    }
    if(thinking){set(form.issue,"Wait for the current reply to finish.");return;}
    char value[KTEXT+1];set(value,skip(form.text[0]));trim(value);
    if(!saveCorrection(form.text[1],value,form.issue,sizeof form.issue))return;
    U saved=MAX_HISTORY+exact(form.text[1]);
    closeDialog();dropIdea();windowLine=0;
    // Keep the search when the new answer still matches.
    for(U pass=0;pass<2;pass++){
        indexLibrary();
        each(i,visibleHistory)if(historyIndex[i]==saved){historyCursor=i;return;}
        *historySearch=0;
    }
}
static void showLibrary(int history){
    if(!history&&channel!=HOME)changeTab(HOME);
    *proposal=0;previewBuilt=0;picker=0;
    pop(history?"Learning history":"For you","");windowType=history?HISTORY_WINDOW:LIBRARY_WINDOW;
    noticePlan=personalFirst=personalRow=historyCursor=0;*historySearch=0;indexLibrary();
    each(i,visiblePlans)if(planIndex[i]+1==habits.preferred)personalRow=i;
}
static void showHistory(void){
    chatPicker=0;showLibrary(1);
}
static void openPlan(U index){
    if(index>=N_PLAN)return;
    Plan *p=habits.plan+index;if(p->merged&&p->merged<=N_PLAN){index=p->merged-1;p=habits.plan+index;}
    if(!p->depth||p->hidden)return;
    char numberText[12]="";numcat(numberText,index+1);U key=getKey(8,numberText);usedKey(key);
    if(position(key)<0){temporary=key;expires=age+120;}
    selectedPlan=index;selectedStep=0;*planText=0;
    if(!habits.paused){
        observeText(H_PLAN,p->versions[0].name,0);p->opened++;
        habits.preferred=index+1;disk.generation++;
    }
    noticePlan=0;
    pop(p->versions[0].name,"");windowKey=key;windowType=TOOL_WINDOW;
}
static void deployPreview(void){
    if(!previewBuilt||channel!=HOME||*draft||picker||popup||scroll)return;
    previewBuilt=0;int index=freePlan();
    if(index<0||!publishPlan(index,&previewPlan)){set(hint,"No free space or the design changed.");return;}
    habits.plan[index].manual=1;disk.generation++;
    post("","Your tool is saved in For you.","Tool ready");openPlan(index);
}
static void setLearning(U on){
    if(!on)dropIdea();
    habits.paused=!on;previousNode=0;clear(editCounts,sizeof editCounts);
    disk.generation++;redraw=1;
}
static void clearLearning(void){
    refreshCopies=1;
    setLearning(0);forgetPatterns();disk.ui.lastReview=0;
    clear(&journal,sizeof journal);clear(disk.older,sizeof disk.older);
    clear(&disk.threads[WEB],sizeof(Thread));*recommendation=0;
    setHistoryBudget(mounted?volumeSectors:0);
    *historySearch=0;historyCursor=personalFirst=windowLine=0;
    suggestCommands=0;indexLibrary();
}
static void learningState(char *out,U cap){
    char s[1024]="";
    set(s,habits.paused?"Paused":"Learning locally");cat(s,"    ");numcat(s,habits.sequence);
    cat(s," actions    ");numcat(s,planCount());cat(s," personal tools\n");
    U n=0;
    each(i,N_ACT)each(j,N_ACT)if(habits.edge[i][j]&&n<8){
        char a[100],b[100];describePart(&habits.nodes[i].part,a,sizeof a);describePart(&habits.nodes[j].part,b,sizeof b);
        cat(s,a);cat(s,"  ->  ");cat(s,b);cat(s,"    ");numcat(s,habits.edge[i][j]);cat(s," times\n");n++;
    }
    if(!n)cat(s,"Use two local tools together three times. Kite can combine them into one view.\n");
    cat(s,"/learning    /personal    /learning pause    /learning clear");copy(out,cap,s);
}
static int personalCommand(const char *q){
    if(eq(q,"/personal")||eq(q,"/tools")||eq(q,"for you")){showLibrary(0);return 1;}
    if(eq(q,"/learning")||eq(q,"/history")){showLibrary(1);return 1;}
    if(eq(q,"/patterns")){char s[1024];learningState(s,sizeof s);post(q,s,"For you");return 1;}
    if(prefix(q,"/recall ")){
        showLibrary(1);set(historySearch,skip(q+8));indexLibrary();return 1;
    }
    if(prefix(q,"/learning ")){
        const char *op=skip(q+10);
        if(eq(op,"pause")||eq(op,"resume")){
            setLearning(eq(op,"resume"));post(q,habits.paused?"Learning paused. Existing tools still work.":"Local learning resumed.","For you");
        }else if(prefix(op,"forget ")){
            U n=number(skip(op+7));int removed=forgetEntry(n);
            post(q,removed?"Removed the history entry. Original chats and tools are separate.":"No entry with that number.","For you");
        }else if(eq(op,"clear")){
            post(q,"This clears activity and automatic tools. Saved answers, chats, files and manual tools remain. Use /learning clear confirm to continue.","For you");
        }else if(eq(op,"clear confirm")){
            clearLearning();post("Learning","Cleared activity and automatic tools. Saved answers remain. Learning is paused.","For you");
        }else post(q,"Try /learning pause, /learning resume, /learning forget 3, or /learning clear.","For you");
        return 1;
    }
    if(prefix(q,"/make ")){
        if(thinking||webWait){set(hint,"Wait for Gemma or choose Stop.");return 1;}
        if(freePlan()<0){post(q,"All ten tool slots are occupied.","For you");return 1;}
        if(find(q,"|")){
            post(q,"Reviewing your design...","Review");
            reviewGenerated(&thread()->turns[thread()->count-1],q+6);
        }else if(e4bReady){post(q,"Designing your tool...","LLM:E4B");startReply(HOME,q);}
        else post(q,"Try /make Study | tasks | notes | focus 25","For you");
        return 1;
    }
    if(prefix(q,"/personal ")){
        const char *arg=skip(q+10);const char *space=find(arg," ");
        U n=number(skip(space?space+1:arg));
        if(!n||n>N_PLAN||!habits.plan[n-1].depth){post(q,"Use /personal to see available tools.","For you");return 1;}
        Plan *p=habits.plan+n-1;
        if(prefix(arg,"undo ")){post(q,undoPlan(n-1)?"Restored the previous version and locked it.":"No earlier version available.","For you");return 1;}
        if(prefix(arg,"hide ")||prefix(arg,"show ")){
            p->hidden=prefix(arg,"hide ");disk.generation++;
            if(p->hidden)each(i,NQUICK)if(disk.shortcuts[i].type==8&&number(disk.shortcuts[i].arg)==n)unlist(i+1);
            post(q,p->hidden?"Tool hidden. /personal show followed by its number restores it.":"Tool restored.","For you");return 1;
        }
        if(prefix(arg,"freeze ")||prefix(arg,"unlock ")){p->fixed=prefix(arg,"freeze ");disk.generation++;}
        if(p->hidden)post(q,"Use /personal show followed by the tool number.","For you");else openPlan(n-1);
        return 1;
    }
    if(prefix(q,"open "))each(i,N_PLAN)if(habits.plan[i].depth&&!habits.plan[i].hidden&&eq(skip(q+5),habits.plan[i].versions[0].name)){openPlan(i);return 1;}
    return 0;
}
static void runComponent(void){
    Plan *p=habits.plan+selectedPlan;Revision *r=p->versions;
    if(selectedStep>=r->count)return;
    Component c=r->part[selectedStep];char value[256];set(value,skip(windowInput));trim(value);
    *windowStatus=*planText=0;redraw=1;
    if(c.kind==P_TABLE){
        if(p->entries>=N_ENTRY){set(windowStatus,"24 records saved. Remove the last one to add more.");return;}
        if(fieldCount(value)!=fieldCount(c.spec)||len(value)>=sizeof p->record[0]){set(windowStatus,"Use one value per column, separated by commas.");return;}
        set(p->record[p->entries],value);p->entries++;*windowInput=0;disk.generation++;set(windowStatus,"Saved locally.");
    }else if(c.kind==P_FORM||c.kind==CALC){
        if(!(c.kind==P_FORM?formula(c.spec,value,planText,sizeof planText):calculate(value,planText,sizeof planText))){
            set(planText,c.kind==P_FORM?"Enter a valid number.":"Check this calculation.");return;
        }
    }else if(c.kind==P_DOC||c.kind==P_READER){
        Document *d=fileById(c.target);if(!d){set(windowStatus,"This file is no longer available.");return;}
        changeTab(FILES);revealFile(d->id);
    }else if(c.kind==P_PREF){
        changeTab(SETTINGS);each(i,P_COUNT)if(prefAt(i)==c.target)prefRow=i;
    }else if(c.kind==FOCUS){
        if(focusUntil(c.target)>currentTime){selectFocus(c.target);act("stop","","");}
        else{skipLearning=1;byId("start",c.target,0);skipLearning=0;}
    }else if(c.kind==NOTES||c.kind==TASKS){
        if(!*value){set(windowStatus,"Type something first.");return;}
        U old=c.kind==NOTES?len(disk.notes):disk.ntask;
        skipLearning=1;act(c.kind==NOTES?"snippet":"add",value,"");skipLearning=0;
        if(old==(c.kind==NOTES?len(disk.notes):disk.ntask)){set(windowStatus,*notice?notice:"No space available.");return;}
        *windowInput=0;set(windowStatus,"Saved locally.");
    }
    observeText(H_PLAN,c.kind==P_TABLE?"Saved a table row":c.kind==P_FORM?"Used a formula":"Used a personal tool step",0);
    if(channel==HOME){
        favourComponent(selectedPlan,selectedStep);
        each(i,r->count)if(samePart(&c,&r->part[i]))selectedStep=i;
    }
}
static void chooseComponent(U i){selectedStep=i;*windowInput=*windowStatus=*planText=0;windowLine=0;redraw=1;}
static void editField(int k,char *buf,U cap){
    U n=len(buf);
    if(k==21)*buf=0;
    else if(k==8&&n)buf[n-1]=0;
    else if(k>=32&&k<127&&n+1<cap){buf[n]=k;buf[n+1]=0;}
    redraw=1;
}
