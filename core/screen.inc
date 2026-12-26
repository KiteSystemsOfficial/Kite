// The guest owns state transitions and serializes the screen for the Mac display.
static U at;
static void push(char c){if(at<KOUT-1)frame[at++]=c;}
static void emit(const char *s){while(*s)push(*s++);}
static void integer(U n){char a[16];emit(decimal(n,a+16));}
static void quote(const char *s){
    push('"');
    while(*s){
        Byte c=*s++;
        if(c=='"'||c=='\\'){push('\\');push(c);}
        else if(c=='\n')emit("\\n");
        else if(c=='\t')emit("\\t");
        else if(c=='\r')emit("\\r");
        else if(c>=32)push(c);
    }push('"');
}
static void key(const char *s){push(',');quote(s);push(':');}
#define field(k,x) do{key(k);quote(x);}while(0)
#define numberfield(k,x) do{key(k);integer(x);}while(0)
static void screen(void){
    at=0;emit("{\"version\":1");
    numberfield("native",mode);numberfield("channel",channel);numberfield("tool",tool);numberfield("pins",disk.pins);
    numberfield("deadline",disk.deadline);numberfield("minutes",focus_min);numberfield("duration",disk.duration);
    numberfield("attachment",doc()?attachment:0);numberfield("serial",disk.serial);numberfield("revision",disk.generation);
    field("notice",notice);field("sheet",sheet);field("name",disk.name);field("notes",disk.notes);
    field("result",result);field("expression",expression);field("reply",answer);
    key("prefs");push('[');each(i,P_COUNT){if(i)push(',');integer(disk.prefs[i]);}push(']');
    key("usage");push('[');each(i,P_COUNT){if(i)push(',');integer(disk.usage[i]);}push(']');
    key("last");push('[');each(i,P_COUNT){if(i)push(',');integer(disk.last[i]);}push(']');
    numberfield("activeKey",activeKey);numberfield("justUsed",justUsed);
    key("places");push('[');each(i,7){if(i)push(',');integer(disk.places[i]);}push(']');
    key("protect");push('[');each(i,7){if(i)push(',');integer(disk.protect[i]);}push(']');
    key("top");push('[');each(i,3){if(i)push(',');integer(disk.top[i]);}push(']');
    key("favourites");push('[');each(i,3){if(i)push(',');integer(disk.fixed[i]);}push(']');
    key("shorts");push('[');emit("null");each(i,NQUICK){
        Quick *r=disk.shortcuts+i;push(',');
        if(!r->type){emit("null");continue;}
        push('[');integer(r->type);push(',');quote(r->arg);push(',');integer(r->count);push(',');integer(r->last);push(']');
    }push(']');
    key("turns");push('[');Thread *t=thread();
    each(i,t?t->count:0){if(i)push(',');Turn *r=&t->turns[i];push('[');quote(r->q);push(',');quote(r->a);push(',');quote(r->kind);push(']');}
    push(']');key("lessons");push('[');
    each(i,disk.nlesson){if(i)push(',');Lesson *l=lessonAt(i);push('[');quote(l->q);push(',');quote(l->a);push(',');integer(l->tool);push(']');}
    push(']');key("files");push('[');
    each(i,disk.nfile){if(i)push(',');Document *d=&disk.files[i];push('[');integer(d->id);push(',');quote(d->name);push(',');integer(len(d->content));push(']');}
    push(']');key("tasks");push('[');
    each(i,disk.ntask){if(i)push(',');push('[');quote(disk.tasks[i].title);push(',');integer(disk.tasks[i].done);push(']');}
    push(']');if(slot&&slot<=disk.nfile){field("preview",disk.files[slot-1].content);field("filename",disk.files[slot-1].name);}
    push('}');frame[at]=0;
}
void boot(int standalone){mode=!!standalone;channel=mode?CHAT:HOME;tool=0;attachment=selectedFile=terminalFile=0;focus_min=25;clear(timers,sizeof timers);trained=~0u;}
const char *serial_reply(void){return answer;}
const char *location(void){return channels[channel];}
int dispatch(void){
    const char *act=event.action,*a=skip(event.a);U i=number(a);
    U oldPins=disk.pins,oldTasks=disk.ntask,oldNotes=len(disk.notes);
    justUsed=calculated=launched=0;dirty=0;slot=0;*notice=*sheet=*answer=*url=0;
    if(!disk.magic){disk.magic=KFS_MAGIC;disk.version=3;disk.top[1]=1;disk.top[2]=2;disk.prefs[P_AUTO]=disk.prefs[P_TIPS]=1;disk.prefs[P_MIN]=25;disk.serial=1;disk.duration=1500;changed();}
    if(disk.magic!=KFS_MAGIC||disk.version!=3||disk.nlesson>NLESSON||disk.nfile>NFILE||disk.ntask>NTASK){set(frame,"{\"error\":\"This disk needs a different version of Kite.\"}");return 0;}
    if(disk.prefs[P_WALL]>2||disk.prefs[P_SIZE]>2||disk.prefs[P_CLOCK]>1||disk.prefs[P_ACCENT]>3||disk.prefs[P_AUTO]>1||disk.prefs[P_TIPS]>1){set(frame,"{\"error\":\"Invalid preferences.\"}");return 0;}
    if(channel==FILES&&!doc())attachment=disk.nfile?disk.files[0].id:0;
    if(eq(act,"init"))selectFocus(disk.prefs[P_MIN]);
    if(eq(act,"setting")){if(!configure(i,number(event.b)))tell("Check that setting and try again.");}
    else if(eq(act,"drive")&&(channel==HOME||channel==CHAT)){
        say(event.b);tag("Files");save_turn(thread(),a);
    }
    else if(eq(act,"send")){trim(event.a);send_line(a);}
    else if(eq(act,"switch"))switch_channel(i);
    else if(eq(act,"tool")){tool=i>CALC?0:i;}
    else if(eq(act,"pin")&&i&&i<=CALC)configure(P_PIN,i);
    else if(eq(act,"forget"))forget(i);
    else if(eq(act,"name")){name_user(a);tell(answer);}
    else if(eq(act,"attach")){attachment=i;if(!doc())attachment=0;}
    else if(eq(act,"import")){if(!store_file(a,event.b))show("error");}
    else if(eq(act,"remove"))remove_file(i);
    else if(eq(act,"preview")){each(j,disk.nfile)if(disk.files[j].id==i)slot=j+1;}
    else if(eq(act,"note")){if(len(event.b)<sizeof disk.notes){set(disk.notes,event.b);changed();tell("Note saved.");}else tell("Notes holds up to 8 KiB.");}
    else if(eq(act,"add"))add_task(a);
    else if(eq(act,"snippet"))note(a);
    else if(eq(act,"check")&&i<disk.ntask){disk.tasks[i].done^=1;changed();}
    else if(eq(act,"delete"))remove_task(i);
    else if(eq(act,"calc"))math_reply(a);
    else if(eq(act,"start")&&i<=180&&i&&event.now){if(timers[i]<=event.now)timers[i]=event.now+i*60;selectFocus(i);changed();}
    else if(eq(act,"stop")){if(focus_min<=180)timers[focus_min]=0;disk.deadline=0;changed();}
    else if(eq(act,"clear")){if(thread()){clear(thread(),sizeof(Thread));changed();}tell("Conversation cleared.");}
    if(channel==FILES){
        if(!doc())attachment=disk.nfile?disk.files[0].id:0;
        selectedFile=attachment;
        each(j,disk.nfile)if(disk.files[j].id==attachment)slot=j+1;
    }else if((channel==HOME||channel==CHAT)&&eq(act,"send")&&doc()&&prefix(kind,"LLM:")){
        each(j,disk.nfile)if(disk.files[j].id==attachment)slot=j+1;
    }
    refreshQuick(act,i,oldPins,oldTasks,oldNotes);
    updateSettings(act,i);
    if(dirty)disk.generation++;
    screen();return dirty;
}
