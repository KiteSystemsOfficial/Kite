// Kite OS and the standalone chat compile this same freestanding engine.
#include "kite.h"
#include "strings.h"
#include "net.h"
#include "math.h"
Event event __attribute__((aligned(16)));
char frame[KOUT] __attribute__((aligned(16)));
enum { HOME, WEB, MAIL, CHAT, SETTINGS, FILES };
enum { NONE, FOCUS, TASKS, NOTES, CALC };
static const char *const channels[]={"Terminal","Browser","Messages","Terminal","Settings","Files"};
static const char *const tools[]={"","Focus","Tasks","Notes","Calculator"};
static U lessonBudget=NLESSON,refreshCopies;
static U launched,calculated,validCalculation;
static U mode,channel,tool,attachment,focus_min,slot,dirty;
static char answer[KTEXT+1],kind[32],sheet[32],notice[256],result[192],url[KTEXT+1],expression[KTEXT+1];
static int configure(U,U);
static void used_pref(U);
// Files is a view over an imported document. Its Mac chat is separate from KFS 2.
static U selectedFile,terminalFile;
static Thread *thread(void){return channel==FILES?0:&disk.threads[channel];}
static void tag(const char *text){set(kind,text);}
static void say(const char *text){set(answer,text);}
static void tell(const char *text){set(notice,text);}
static void show(const char *what){set(sheet,what);}
static void changed(void){dirty=1;}
static void reply_number(U n){numcat(answer,n);}
static U app(const char *s){
    char cleaned[48];normalize(s,cleaned,sizeof cleaned);s=cleaned;
    each(i,5)if(eq(s,tools[i]))return i;
    if(eq(s,"timer"))return FOCUS;
    if(eq(s,"calc"))return CALC;
    if(eq(s,"note"))return NOTES;
    if(eq(s,"list")||eq(s,"todo"))return TASKS;
    return 0;
}
static void open_tool(U id){if(id&&id<=CALC){tool=launched=id;tag(tools[id]);}}
static void switch_channel(U ch){
    if(ch>FILES)return;
    if(mode&&ch!=CHAT&&ch!=SETTINGS&&ch!=FILES){tell("Open Kite OS to use Terminal, Browser and Chat.");return;}
    if(!mode&&ch==CHAT)return;
    if(ch!=channel){
        if(channel==FILES)selectedFile=attachment;
        if(channel==HOME||channel==CHAT)terminalFile=attachment;
        channel=ch;tool=0;
        attachment=channel==FILES?selectedFile:channel==HOME||channel==CHAT?terminalFile:0;
    }
}
static Document *doc(void){
    if(attachment)each(i,disk.nfile)if(disk.files[i].id==attachment)return &disk.files[i];
    return 0;
}
static void save_turn(Thread *t,const char *q){
    if(t->count>=NHISTORY){move_left(t->turns,t->turns+1,(NHISTORY-1)*sizeof(Turn));t->count--;}
    Turn *turn=&t->turns[t->count++];
    set(turn->q,q);set(turn->a,answer);set(turn->kind,kind);changed();
}
static int learn(const char *q,const char *a,U action,int edit){
    q=skip(q);a=skip(a);
    if(!*q||(!*a&&!action)){tell("Add a question and a reply or a shortcut.");return 0;}
    if(len(q)>KTEXT||len(a)>KTEXT){tell("Keep each field within 1,024 bytes.");return 0;}
    int i=exact(q);
    if(edit>=0&&edit<(int)disk.nlesson){
        if(i>=0&&edit!=i){tell("That question belongs to another lesson. Edit it in Learning history.");return 0;}i=edit;
    }
    if(i<0){if(disk.nlesson>=lessonBudget){tell("Memory is full. Remove a lesson to make room.");return 0;}i=disk.nlesson++;}
    Lesson *m=lessonAt(i);
    if(i+1<disk.nlesson||m->q[0])refreshCopies=1;
    clear(m,sizeof *m);
    set(m->q,q);trim(m->q);set(m->a,a);trim(m->a);
    m->tool=action<=CALC?action:0;
    disk.serial++;train_personal();changed();tell("Lesson learned. Try asking me now.");return 1;
}
static void forget(U i){
    if(i>=disk.nlesson){tell("No lesson at that number.");return;}
    for(U j=i+1;j<disk.nlesson;j++)*lessonAt(j-1)=*lessonAt(j);
    refreshCopies=1;
    --disk.nlesson;clear(lessonAt(disk.nlesson),sizeof(Lesson));disk.serial++;train_personal();changed();tell("Lesson removed.");
}
static void memories(void){
    show("memory");tag("Memory");
    say("I know ");reply_number(disk.nlesson);cat(answer,disk.nlesson==1?" lesson.":" lessons.");
    if(disk.name[0]){cat(answer," I call you ");cat(answer,disk.name);cat(answer,".");}
    each(i,disk.nlesson){
        if(len(answer)+len(lessonAt(i)->q)>940){cat(answer,"\n…");break;}
        cat(answer,"\n");reply_number(i+1);cat(answer,". ");cat(answer,lessonAt(i)->q);
    }
    if(!disk.nlesson)cat(answer," Correct a reply in Terminal to save it.");
}
static void list_files(void){
    show("files");tag("Files");say(disk.nfile?"Local files":"Choose New to create a file.");
    each(i,disk.nfile){cat(answer,"\n");cat(answer,disk.files[i].name);cat(answer,"   ");reply_number(len(disk.files[i].content));cat(answer," B");}
}
static int file_index(const char *name){each(i,disk.nfile)if(eq(disk.files[i].name,name))return i;return -1;}
static int store_file(const char *name,const char *body){
    if(!*name||!*body||len(name)>127||len(body)>KFILE){tell("Use a name up to 127 bytes and up to 32 KiB of text.");return 0;}
    if(file_index(name)>=0){tell("That name is taken. Rename the file or remove the old copy.");return 0;}
    if(disk.nfile>=NFILE){tell("Files is full. Remove a copy first.");return 0;}
    Document *d=&disk.files[disk.nfile++];set(d->name,name);set(d->content,body);d->id=++disk.serial;
    attachment=d->id;changed();tell(channel==FILES?"Imported a local copy.":"Attached a local copy.");return 1;
}
static void remove_file(U id){
    each(i,disk.nfile)if(disk.files[i].id==id){
        move_left(&disk.files[i],&disk.files[i+1],(disk.nfile-i-1)*sizeof(Document));
        clear(&disk.files[--disk.nfile],sizeof(Document));
        if(attachment==id)attachment=0;
        changed();tell("Removed the local copy.");return;
    }
}
// Extractive document QA: score sentence spans, quote the best matches, never fetch a URL.
static void read_file(const char *q,int summary){
    Document *d=doc();if(!d){say("Attach a text file first. I can pull out its key sentences or find a passage.");show("files");return;}
    Features query;features(q,&query);
    const char *p=d->content;U best[3]={0},pos[3]={0},line=0;
    char spans[3][294]={{0}};
    while(*(p=skip(p))){
        const char *s=p;while(*p&&*p!='\n'&&*p!='!'&&*p!='?'&&(*p!='.'||(p[1]&&!white(p[1])))&&p-s<290)p++;
        if(*p&&p-s<290)p++;
        char tmp[294];write_n(tmp,sizeof tmp,s,p-s);trim(tmp);if(!*tmp)continue;
        Features f;features(tmp,&f);line++;
        U points=summary?(10+(f.count>=5?25:0)+(line==1?25:0)+20/line+(f.count>16?16:f.count)):common(&query,&f)*100;
        if(points)each(j,3)if(points>best[j]){
            for(U k=2;k>j;k--){best[k]=best[k-1];pos[k]=pos[k-1];set(spans[k],spans[k-1]);}
            best[j]=points;pos[j]=line;set(spans[j],tmp);break;
        }
    }
    tag("File excerpt");
    if(!best[0]){say("I couldn’t match those words in ");cat(answer,d->name);cat(answer,". Try a term from the text or ask for a summary.");return;}
    say("");U n=summary?3:1;
    each(i,n){
        int idx=-1;each(j,n)if(best[j]&&(idx<0||pos[j]<pos[idx]))idx=j;
        if(idx<0)break;
        if(i)cat(answer,"\n");cat(answer,spans[idx]);best[idx]=0;
    }
    cat(answer,"\n— ");cat(answer,d->name);
}
static int add_task(const char *s){
    if(!*skip(s)||len(s)>255){tell("Enter up to 255 bytes for this task.");return 0;}
    if(disk.ntask>=NTASK){tell("Remove a task to make space for another.");return 0;}
    Task *t=&disk.tasks[disk.ntask++];set(t->title,skip(s));t->done=0;changed();return 1;
}
static void remove_task(U i){
    if(i>=disk.ntask)return;
    move_left(&disk.tasks[i],&disk.tasks[i+1],(disk.ntask-1-i)*sizeof(Task));
    clear(&disk.tasks[--disk.ntask],sizeof(Task));changed();
}
static void task_list(void){
    open_tool(TASKS);
    if(!disk.ntask){say("Your checklist is empty. Add a task below.");return;}
    say("");each(i,disk.ntask){
        if(i)cat(answer,"\n");reply_number(i+1);cat(answer,disk.tasks[i].done?" [x] ":" [ ] ");cat(answer,disk.tasks[i].title);
    }
}
static void note(const char *s){
    open_tool(NOTES);
    if(!*s){say(*disk.notes?disk.notes:"Your notebook is ready. Write a note below.");return;}
    if(len(disk.notes)+len(s)+1>=sizeof disk.notes){say("Your notebook is full. Trim it before adding another line.");return;}
    if(*disk.notes)cat(disk.notes,"\n");cat(disk.notes,s);changed();say("Added that line to Notes.");
}
// Duration is the stable identity used by getKey(FOCUS,...). A selection
// changes the visible clock only. Closing a card leaves all clocks running.
static U timers[181];
static U focusUntil(U minutes){return minutes&&minutes<=180?timers[minutes]:0;}
static void selectFocus(U minutes){
    focus_min=minutes&&minutes<=180?minutes:disk.prefs[P_MIN];
    disk.deadline=focusUntil(focus_min);disk.duration=focus_min*60;
}
static U countTimers(U now){
    U n=0;for(U i=1;i<=180;i++)if(timers[i]>now)n++;return n;
}
static U expireTimers(U now){
    U expired=0;
    for(U i=1;i<=180;i++)if(timers[i]&&timers[i]<=now){timers[i]=0;expired=i;}
    disk.deadline=focusUntil(focus_min);return expired;
}
static void focus(const char *s){
    open_tool(FOCUS);
    const char *digits=s;
    while(*digits&&!digit(*digits))digits++;
    U n=number(digits);
    if(!n){
        static const char *const words[]={"zero","one","two","three","four","five","six","seven","eight","nine","ten","fifteen","twenty","thirty","forty","sixty"};
        static const U values[]={0,1,2,3,4,5,6,7,8,9,10,15,20,30,40,60};
        each(i,16)if(token(s,words[i]))n+=values[i];
    }
    if(token(s,"hour")||token(s,"hours"))n=n>3?181:(n?n:1)*60;
    selectFocus(n);
    if(disk.deadline>event.now){say("Your timer is running. There are ");reply_number((disk.deadline-event.now+59)/60);cat(answer," minutes left, rounded up.");return;}
    if(!event.now){say("Try one small goal for ");reply_number(focus_min);cat(answer," minutes. A live timer needs a system clock.");return;}
    say("I’ve set up a ");reply_number(focus_min);cat(answer,"-minute timer. Choose Start timer to begin.");
}
static void math_reply(const char *s){
    open_tool(CALC);set(expression,s);calculated=1;validCalculation=calculate(s,result,sizeof result);say(result);
}
static void name_user(const char *s){
    if(len(s)>=sizeof disk.name){say("I need a shorter name, under 96 bytes.");return;}
    if(!eq(disk.name,s))used_pref(P_NAME);
    set(disk.name,s);trim(disk.name);U n=len(disk.name);
    if(n&&disk.name[n-1]=='.')disk.name[n-1]=0;
    changed();say(*disk.name?"I’ll call you ":"I cleared your name.");if(*disk.name){cat(answer,disk.name);cat(answer,".");}tag("Memory");
}
static void correctionHelp(void){
    say("Reply with a correction, or choose Learn answer in For you > History.");
}
static void home_help(void){
    tag("Guide");
    say("Reply with a correction or use For you > History. /memory lists saved answers.\n"
        "/name Alex    /calc (8+4)*3    /focus 15    /start    /stop\n"
        "/task Read    /tasks    /done 1    /note Idea    /notes\n"
        "/write name | text    /ls    /cat name    /summary    /detach\n"
        "/shortcuts    /settings    /clear    /status    /about\n"
        "/model    /ask question    F9 stops Gemma\n"
        "/control    /do request    /search question    /browse URL\n"
        "/inspect abc    /vm    /vm test    /linux64    F8 stops Linux");
}
static void new_channel(U dest){
    if(mode&&dest!=SETTINGS&&dest!=CHAT&&dest!=FILES){say("Browser and WhatsApp are available in Kite OS. Open the Kite OS app to use them.");return;}
    switch_channel(dest);say("Opened ");cat(answer,channels[dest]);cat(answer,".");tag("System");
    if(dest==MAIL&&!event.now)cat(answer," WhatsApp Web is available in the Firefox edition. Use /terminal to return.");
}
static int command(const char *s){
    int slash=*s=='/';if(slash)s++;
    if(!slash&&!disk.ui.commands&&!prefix(s,"open ")&&!eq(s,"settings"))return 0;
    if(!slash&&!eq(s,"help")&&!eq(s,"ls")&&!eq(s,"clear")&&!eq(s,"whoami")&&!eq(s,"pwd")&&!prefix(s,"cat ")&&!prefix(s,"open ")&&!prefix(s,"echo ")&&!eq(s,"uname")&&!eq(s,"settings"))return 0;
    char op[40];const char *p=s;while(*p&&!white(*p))p++;
    write_n(op,sizeof op,s,p-s);p=skip(p);
    tag("System");
    if(eq(op,"clear")){clear(thread(),sizeof(Thread));say("Conversation cleared.");changed();return 2;}
    if(eq(op,"help"))home_help();
    else if(eq(op,"about")||eq(op,"uname")){say("Kite OS • " KITE_ARCH_NAME " • KFS 3 • Google Gemma 4 E4B");}
    else if(eq(op,"echo"))say(p);
    else if(eq(op,"pwd"))say("/home/files");
    else if(eq(op,"whoami"))say(*disk.name?disk.name:"Local user");
    else if(eq(op,"name"))name_user(p);
    else if(eq(op,"teach"))correctionHelp();
    else if(eq(op,"memory"))memories();
    else if(eq(op,"forget")){forget(number(p)-1);say(notice);*notice=0;}
    else if(eq(op,"files")||eq(op,"ls"))list_files();
    else if(eq(op,"shortcuts")||eq(op,"apps")){show("shortcuts");say("Open Focus, Tasks, Notes or Calculator.");}
    else if(eq(op,"ask")){
        if(!*p)say("Follow /ask with a question for the local language model.");
        else if(!prefix(event.c,"LLM:"))say("Gemma is offline. You can still use saved lessons.");
        else{tag("Uncertain");say("The local model could not finish this answer. Try /ask again.");}
    }
    else if(eq(op,"write")){
        const char *sep=find(p,"|");if(!sep)say("Use /write name.txt | contents");
        else{char name[KTEXT+1];write_n(name,sizeof name,p,sep-p);trim(name);store_file(name,skip(sep+1));say(notice);*notice=0;}
    }
    else if(eq(op,"cat")||eq(op,"attach")){
        int i=file_index(p);
        if(i<0)say("File not found. Type /ls to see your files.");
        else{Document *d=&disk.files[i];attachment=d->id;say(eq(op,"cat")?d->content:"Attached a local copy.");if(len(d->content)>KTEXT&&eq(op,"cat")){cut(answer,962);cat(answer,"\n… Open Files to read the full text.");}}
    }
    else if(eq(op,"detach")){attachment=0;say("File detached.");}
    else if(eq(op,"summary"))read_file("",1);
    else if(eq(op,"calc"))math_reply(p);
    else if(eq(op,"focus")||eq(op,"timer"))focus(p);
    else if(eq(op,"notes")||eq(op,"note"))note(p);
    else if(eq(op,"task")){open_tool(TASKS);if(add_task(p))say("Added to your checklist.");else say(notice);}
    else if(eq(op,"tasks"))task_list();
    else if(eq(op,"done")){U i=number(p)-1;if(i<disk.ntask){disk.tasks[i].done=1;changed();task_list();}else say("Try /tasks to see the numbers.");}
    else if(eq(op,"hide")){tool=0;say("Tool closed.");}
    else if(eq(op,"pin")||eq(op,"unpin")){
        U i=app(p);if(!i)say("Choose focus, tasks, notes or calculator.");
        else{int pin=eq(op,"pin");if(pin!=!!(disk.pins&(1u<<i)))configure(P_PIN,i);say(pin?"Pinned to the bottom bar.":"Unpinned.");}
    }
    else if(eq(op,"terminal")||eq(op,"home")||(mode&&eq(op,"chat")))new_channel(mode?CHAT:HOME);
    else if(eq(op,"settings"))new_channel(SETTINGS);
    else if(eq(op,"messages")||eq(op,"chat")||eq(op,"whatsapp"))new_channel(MAIL);
    else if(eq(op,"browser"))new_channel(WEB);
    else if(eq(op,"open")){
        if(prefix(p,"the "))p=skip(p+4);
        U t=app(p);
        if(eq(p,"apps")||eq(p,"shortcuts")){show("shortcuts");say("Open Focus, Tasks, Notes or Calculator.");}
        else if(t){open_tool(t);say("Opened ");cat(answer,tools[t]);cat(answer,".");}
        else if(eq(p,"settings"))new_channel(SETTINGS);
        else if(eq(p,"browser"))new_channel(WEB);
        else if(eq(p,"messages")||eq(p,"chat")||eq(p,"whatsapp"))new_channel(MAIL);
        else if(eq(p,"files")){if(event.now)new_channel(FILES);else list_files();}
        else if(eq(p,"memory"))memories();
        else say("Try /open notes, tasks, focus, calculator, browser, files or chat.");
    }
    else say("I don’t know that command. Try /help.");
    return 1;
}
#include "chat.inc"
#include "shortcuts.inc"
#include "screen.inc"
