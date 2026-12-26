// Store submitted questions, deliberate gestures and explicitly chosen excerpts.
// Never hook the keyboard driver, website inputs, clipboard, or notifications.
#define journal (disk.profile.journal)
static U calendarDate,editCounts[6];
static const char *const historySource[H_SOURCE_COUNT]={"Terminal","Search","Message excerpt","Reader","Settings","Files","Page excerpt","Action","Tool","Personal","Page question","Messages request","Workflow"};
static U historyBudget=N_JOURNAL;
static void setHistoryBudget(U sectors){
    historyBudget=learningLimit(sectors);
    lessonBudget=sectors<16384?128:sectors>=65536?NLESSON:128+sectors/256;
    if(lessonBudget>NLESSON)lessonBudget=NLESSON;
    if(disk.nlesson>lessonBudget&&disk.nlesson<=NLESSON)lessonBudget=disk.nlesson;
    // Preserve older entries after a move to a smaller supported volume.
    if(journal.count>historyBudget&&journal.count<=MAX_HISTORY)historyBudget=journal.count;
}
static Observation *observation(U i){return historySlot(&disk,i);}
static int privateText(const char *s){
    if(!s||!*s||*s=='/'||find(s,"://")||find(s,"@")||find(s,"=>"))return 1;
    if(has_any(s,"password|passcode|secret|pin|key|private|otp|verification|code|token|card|login|sign in|log in|recovery|address|phone|account|confidential|session|cookie|cookies|bearer|api key|apikey|api_key|access key|passphrase|pass phrase|security question|two factor|2fa|mfa|authenticator|authentication|social security|passport|bank|payment|credit|debit|wallet|seed phrase|health|medical|diagnosis|prescription|dob|birthday|date of birth|location|home address|ssn|routing|cvv|email|e-mail|salary|credentials|do not remember|don't remember|my name|forget|teach|call me"))return 1;
    if(find(s,"www.")||find(s,".com/")||find(s,".org/")||find(s,"?token=")||find(s,"?key=")||
       find(s,"-----BEGIN")||find(s,"sk-")||find(s,"ghp_")||find(s,"eyJ")||find(s,"/home/"))return 1;
    U digits=0,run=0;
    while(*s){
        if(digit(*s))digits++;
        if(white(*s))run=0;else run++;
        if(digits>=6||run>28||(Byte)*s<32)return 1;
        s++;
    }
    return 0;
}
static void observeText(U source,const char *content,U edits){
    if(disk.profile.learning.paused||source>=H_SOURCE_COUNT||privateText(content))return;
    char text[512];set(text,content);trim(text);if(!*text)return;
    Observation entry={0};U index=journal.count,cold=N_JOURNAL;
    each(j,journal.count){
        Observation *prior=observation(j);
        if(prior->source==source&&eq(text,prior->body)){index=j;entry=*prior;break;}
        if(j>=N_JOURNAL){
            // A frequent record gets a bounded reprieve, never a permanent lock.
            Observation *old=observation(cold);
            U a=prior->count>8?8:prior->count,b=old->count>8?8:old->count;
            if(journal.serial-prior->number+8*b>journal.serial-old->number+8*a)cold=j;
        }
    }
    if(index==journal.count){
        if(index<historyBudget)journal.count++;
        else index=journal.count>N_JOURNAL?cold:N_JOURNAL-1;
    }
    // Rotate only the hot set. A repeat can promote any older record,
    // touching at most one additional slot on disk.
    if(index>=N_JOURNAL){*observation(index)=journal.items[N_JOURNAL-1];index=N_JOURNAL-1;}
    for(U j=index;j>0;j--)journal.items[j]=journal.items[j-1];
    entry.source=source;entry.number=++journal.serial;entry.day=calendarDate;
    if(entry.count<1000000)entry.count++;entry.edits+=edits;
    set(entry.body,text);journal.items[0]=entry;disk.generation++;
}
static int forgetEntry(U id){
    each(i,journal.count)if(observation(i)->number==id){
        refreshCopies=1;U last=--journal.count;
        if(i<N_JOURNAL){
            U end=last<N_JOURNAL?last:N_JOURNAL-1;
            for(U j=i;j<end;j++)journal.items[j]=journal.items[j+1];
            i=end;
            if(last>=N_JOURNAL){
                U newest=N_JOURNAL;
                for(U j=N_JOURNAL+1;j<=last;j++)if(observation(j)->number>observation(newest)->number)newest=j;
                *observation(i)=*observation(newest);i=newest;
            }
        }
        if(i!=last)*observation(i)=*observation(last);
        clear(observation(last),sizeof(Observation));disk.generation++;return 1;
    }
    return 0;
}
// A recurring question can fill the sidebar draft. It never runs itself.
static const char *usualPageQuestion(void){
    if(disk.profile.learning.paused)return "";
    const Observation *best=0;
    each(i,journal.count){
        Observation *o=observation(i);
        if(o->source!=H_PAGE_QUESTION||o->count<2||len(o->body)>80||privateText(o->body)||
           !has_any(o->body,"this|page|here|article|text|passage|author|explain|summarize|summarise")||
           has_any(o->body,"save|share|send|download|delete|copy|task|note"))continue;
        if(!best||o->count>best->count||(o->count==best->count&&o->number>best->number))best=o;
    }
    return best?best->body:"";
}
static FileHistory *historyFor(U id,int create){
    if(!id)return 0;
    FileHistory *vacant=0;
    each(i,NFILE){
        FileHistory *f=disk.profile.file+i;
        if(f->id==id)return f;
        if(!f->id)vacant=f;
    }
    if(!create)return 0;
    if(!vacant)each(i,NFILE){
        FileHistory *f=disk.profile.file+i;int used=0;
        each(k,disk.nfile)if(disk.files[k].id==f->id)used=1;
        if(!used){vacant=f;break;}
    }
    if(vacant){clear(vacant,sizeof *vacant);vacant->id=id;}
    return vacant;
}
static void changedFile(U id){
    FileDetails *rights=details(id,0);if(rights)rights->flags&=~F_RUN;
    FileHistory *f=historyFor(id,1);
    if(f){f->date=calendarDate;clear(&f->latest,sizeof(Turn));disk.generation++;}
}
static void fileQuestion(U id,const char *question){
    FileHistory *f=historyFor(id,1);if(!f)return;
    set(f->latest.q,question);*f->latest.a=0;disk.generation++;
}
static void rememberFileAnswer(U id,const char *reply,int model){
    FileHistory *f=historyFor(id,1);if(!f)return;
    set(f->latest.a,reply);set(f->latest.kind,model?"Gemma 4 E4B":"Kite");disk.generation++;
}
