// Direct replacements also work offline. A follow-up question or an
// ambiguous disagreement is not permission to store a new answer.
static int replacement(const char *s){
    if(!*s||*s=='/'||find(s,"?")||privateText(s))return 0;
    static const char *const avoid[]={"fine","okay","ok","right","correct","wrong","incorrect","no","thanks","not","a question","probably","maybe","possible","just","not sure","actually","never mind","alright","interesting","great","good","all right","hard to say"};
    each(i,sizeof avoid/sizeof avoid[0]){
        const char *a=avoid[i];if(prefix(s,a)&&!word(s[len(a)]))return 0;
    }
    return word(*s)||*s=='-'||*s=='"';
}
static const char *correctionText(const char *s){
    if(privateText(s)||find(s,"?"))return 0;
    static const char *const preface[]={
        "no","nope","actually","sorry","that’s incorrect","that's incorrect","that is incorrect",
        "that's wrong","that’s wrong","that is wrong","that's not right","that’s not right",
        "that's not quite right","that isn't right","that's not correct","that is not correct",
        "you got that wrong","not quite","not exactly","correction"
    };
    static const char *const lead[]={
        "the correct answer is ","the right answer is ","that should be corrected to ",
        "the answer should be ","the correct answer should be ","the correct value is ",
        "the answer is actually ","it is actually ","it's actually ","it’s actually ",
        "the answer is ","it should be ","that should be ","it's ","it’s ","it is ",
        "they're ","they’re ","they are ","that is "
    };
    U marked=0;
    for(U part=0;part<3;part++){
        const char *before=s;
        each(i,sizeof preface/sizeof preface[0])if(prefix(s,preface[i])){
            const char *end=s+len(preface[i]);
            if(!white(*end)&&*end!=','&&*end!='.'&&*end!=':'&&*end!='!')continue;
            if(eq(preface[i],"correction")&&*end==':'&&replacement(skip(end+1)))return skip(end+1);
            while(white(*end)||*end==','||*end=='.'||*end==':'||*end=='!')end++;
            s=end;marked=1;break;
        }
        if(s==before)break;
    }
    each(i,sizeof lead/sizeof lead[0])if((marked||i<10)&&prefix(s,lead[i])){
        const char *value=skip(s+len(lead[i]));
        return replacement(value)?value:0;
    }
    return 0;
}
// Both routes store inert text through the same validation and upsert.
// Neither commands nor a generated action can run through this interface.
static int saveCorrection(const char *q,const char *value,char *err,U cap){
    int old=exact(q);
    if(old>=0&&lessonAt(old)->tool){copy(err,cap,"This question opens a shortcut.");return 0;}
    if(privateText(q)||privateText(value)){
        copy(err,cap,"Keep sensitive details, links and commands out of saved answers.");return 0;
    }
    if(!learn(q,value,0,old)){copy(err,cap,notice);*notice=0;return 0;}
    *notice=0;disk.generation++;return 1;
}
static int updateAnswer(Turn *r,const char *value){
    if(!saveCorrection(r->q,value,hint,sizeof hint)){redraw=1;return 0;}
    set(r->a,value);set(r->kind,"Corrected");
    if(len(r->q)<sizeof journal.items[0].body)observeText(H_TERMINAL,r->q,1);
    dropIdea();scrollFile=0;set(hint,"Correction saved in Learning history.");redraw=1;return 1;
}
// For less structured corrections, Gemma may select only an exact span
// supplied by this user in this turn. No web, file or tool prompts enter here.
static U correctionRoom,correctionRevision;
static int correctionPrompt(GPrompt *p,const char *text){
    Thread *t=&disk.threads[HOME];if(t->count<2)return 0;
    Turn *r=t->turns+t->count-2;
    char input[2200]="Question: ";cat(input,r->q);cat(input,"\nUser feedback: ");cat(input,text);
    return gemma_turn(p,G_SYSTEM,"Extract the new correct answer to the question from the user's feedback. Reply with only a verbatim span copied from the feedback. Omit disagreement or explanations. If there is no explicit replacement, a request, or uncertainty, output NONE.")&&
           gemma_turn(p,G_USER,input)&&gemma_turn(p,G_MODEL,0);
}
static void finishCorrection(Turn *out,const char *result){
    Thread *t=&disk.threads[HOME];
    set(out->kind,"System");
    set(out->a,"I couldn’t confirm a replacement. Nothing was saved. You can correct the answer in For you > History.");
    if(channel!=HOME||t->count<2||out!=t->turns+t->count-1||!canCorrect(out-1)||
       popup||doc()||habits.paused||correctionRoom!=disk.user.roomIndex||correctionRevision!=disk.serial)return;
    char value[KTEXT+1];set(value,skip(result));trim(value);
    U n=len(value);
    if(n>=2&&*value=='"'&&value[n-1]=='"'){value[n-1]=0;move_left(value,value+1,n-1);n-=2;}
    if(n&&value[n-1]=='.'&&!find(out->q,value))value[--n]=0;
    if(!n||prefix(value,"NONE")||!replacement(value))return;
    const char *at=find(out->q,value);
    if(!at||(at>out->q&&word(at[-1]))||word(at[n]))return;
    write_n(value,sizeof value,at,n);
    if(!updateAnswer(out-1,value))return;
    clear(out,sizeof *out);t->count--;
}
static int correctReply(const char *text){
    Thread *t=thread();
    if(channel!=HOME||thinking||doc()||habits.paused||scroll||*proposal||suggestCommands||previewBuilt||
       !t->count||privateText(text)||find(text,"?"))return 0;
    Turn *r=t->turns+t->count-1;
    if(!canCorrect(r)||privateText(r->q))return 0;
    const char *value=correctionText(text);
    if(value){
        if(updateAnswer(r,value)){editCounts[HOME]=0;draftText("");}
        return 1;
    }
    if(!e4bReady||!has_any(text,"you got that wrong|you got it wrong|you got the wrong|that's not quite right|that’s not quite right|that's incorrect|that's not correct|that's not right|you mixed up|you've mixed up|you mixed that up|you have that backwards|you got that backwards|that's wrong|that’s wrong|i need to correct|let me correct|the correct one|not quite,|not quite.|no, i keep|actually, i keep|no, i put"))return 0;
    editCounts[HOME]=0;draftText("");*hint=0;
    post(text,"Checking the correction…","LLM:E4B");
    checkingCorrection=1;correctionRoom=disk.user.roomIndex;correctionRevision=disk.serial;
    startReply(HOME,text);return 1;
}
