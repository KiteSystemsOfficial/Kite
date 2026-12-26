// A place belongs to an action, not a tool. Keys are 1-based indexes into
// a bounded action history. Only a new challenger can change an occupied place.
static U activeKey,justUsed;
static int position(U id){
    if(id)each(j,7)if(disk.places[j]==id)return (int)j;
    return -1;
}
static int weakest(void){
    int best=-1;
    each(j,7){
        if(!disk.places[j])return (int)j;
        if(disk.protect[j])continue;
        if(best<0){best=j;continue;}
        Quick *a=disk.shortcuts+disk.places[j]-1,*b=disk.shortcuts+disk.places[best]-1;
        if(a->count<b->count||(a->count==b->count&&a->last<b->last))best=j;
    }
    return best;
}
static void unlist(U key){
    int old=position(key);
    if(old>=0){disk.places[old]=0;disk.protect[old]=0;}
    if(activeKey==key)activeKey=0;
    clear(disk.shortcuts+key-1,sizeof(Quick));changed();
}
static U getKey(U type,const char *arg){
    char text[KTEXT+1];set(text,skip(arg));trim(text);
    if(type==CALC){U i=0;for(char *p=text;*p;p++)if(!white(*p))text[i++]=*p;text[i]=0;}
    U first=0,old=0;
    each(j,NQUICK){
        Quick *r=&disk.shortcuts[j];
        if(r->type==type&&eq(r->arg,text))return j+1;
        if(!first&&!r->type)first=j+1;
        if(position(j+1)<0&&(!old||r->last<disk.shortcuts[old-1].last))old=j+1;
    }
    U key=first?first:old;
    Quick *r=&disk.shortcuts[key-1];
    clear(r,sizeof *r);r->type=type;set(r->arg,text);changed();return key;
}
static void favouriteKey(U key,int to){
    if(!key||key>NQUICK||!disk.shortcuts[key-1].type||to>=7)return;
    int from=position(key);
    if(to<0){if(from>=0)disk.protect[from]=0;changed();return;}
    if(disk.protect[to]&&from!=to){tell("Unstar that spot first.");return;}
    if(from>=0&&from!=to){
        disk.places[from]=disk.places[to];disk.protect[from]=0;
    }
    disk.places[to]=key;disk.protect[to]=1;changed();
}
static void usedKey(U key){
    Quick *r=&disk.shortcuts[key-1];r->last=disk.generation+1;
    if(r->count<10000000)r->count++;
    activeKey=justUsed=key;changed();
    if(position(key)>=0||r->count<2)return;
    int j=weakest();
    if(j>=0&&(!disk.places[j]||r->count>disk.shortcuts[disk.places[j]-1].count))
        disk.places[j]=key;
}
static void repeatQuick(U key){
    if(!key||key>NQUICK)return;
    Quick *r=&disk.shortcuts[key-1];
    if(!r->type)return;
    if(r->type==6){
        int idx=exact(r->arg);
        if(idx<0||!lessonAt(idx)->tool){tell("This phrase has changed.");return;}
        open_tool(lessonAt(idx)->tool);say(lessonAt(idx)->a);tag("Learned");
        if(!*answer)say("Shortcut opened.");
        if(thread())save_turn(thread(),r->arg);
    }else if(r->type==5)tool=5;
    else if(r->type==CALC&&*r->arg)math_reply(r->arg);
    else{
        open_tool(r->type);
        if(r->type==FOCUS)selectFocus(*r->arg?number(r->arg):disk.prefs[P_MIN]);
        if(r->type==CALC)*expression=*result=0;
    }
    usedKey(key);
}
static void refreshQuick(const char *op,U index,U pins,U tasks,U noteSize){
    if(eq(op,"quick"))repeatQuick(index);
    else if(eq(op,"star"))favouriteKey(index,event.b[0]=='-'?-1:(int)number(event.b));
    else if(eq(op,"dropQuick")&&index>0&&index<=NQUICK)unlist(index);
    else if(pins!=disk.pins){
        for(U t=1;t<=4;t++)if((pins^disk.pins)&(1u<<t)){
            U id=getKey(t,"");int pos=position(id);
            if(disk.pins&(1u<<t)){
                if(pos<0)pos=weakest();
                if(pos<0){say("All seven spots are starred. Unstar one first.");tell(answer);
                    if(eq(op,"send")&&thread()&&thread()->count)set(thread()->turns[thread()->count-1].a,answer);}
                else favouriteKey(id,pos);
            }else favouriteKey(id,-1);
        }
    }else if(eq(op,"weather")&&*event.b){
        tool=5;usedKey(getKey(5,event.b));say("Weather for ");cat(answer,event.b);cat(answer,". Looking up the forecast.");
        tag("Weather");if(thread())save_turn(thread(),event.a);
    }else if(eq(op,"send")&&launched&&tool&&eq(kind,"Learned")){
        usedKey(getKey(6,event.a));
    }else if((eq(op,"send")&&launched&&tool)||eq(op,"calc")||eq(op,"start")||
             (eq(op,"tool")&&tool)||(eq(op,"add")&&disk.ntask>tasks)||(eq(op,"snippet")&&len(disk.notes)>noteSize)){
        U type=eq(op,"add")?TASKS:eq(op,"snippet")?NOTES:eq(op,"start")?FOCUS:tool;
        char detail[KTEXT+1]="";
        if(type==CALC&&calculated){
            if(!validCalculation){activeKey=0;return;}
            set(detail,expression);
        }else if(type==FOCUS&&!eq(op,"tool"))numcat(detail,focus_min);
        else if(type==TASKS&&disk.ntask>tasks)set(detail,disk.tasks[disk.ntask-1].title);
        else if(type==NOTES&&len(disk.notes)>noteSize)set(detail,disk.notes+noteSize+(noteSize?1:0));
        if(type>=1&&type<=4)usedKey(getKey(type,detail));
    }
    if(!tool)activeKey=0;
    // Forget removed notes, tasks and lesson triggers instead of keeping a hidden copy.
    each(i,NQUICK){
        Quick *r=&disk.shortcuts[i];if(!*r->arg)continue;
        if(r->type==6){int idx=exact(r->arg);if(idx<0||!lessonAt(idx)->tool)unlist(i+1);}
        if(r->type==NOTES&&!find(disk.notes,r->arg))unlist(i+1);
        if(r->type==TASKS){
            int live=0;each(j,disk.ntask)if(eq(r->arg,disk.tasks[j].title))live=1;
            if(!live)unlist(i+1);
        }
    }
    disk.pins=0;
    each(j,7)if(disk.protect[j]&&disk.places[j]){
        Quick *r=&disk.shortcuts[disk.places[j]-1];
        if(!*r->arg&&r->type<=4)disk.pins|=1u<<r->type;
    }
}
static void updateSettings(const char *op,U i){
    if(eq(op,"favourite")&&i<P_COUNT){
        int from=-1;each(j,3)if(disk.top[j]==i)from=(int)j;
        int to=event.b[0]=='-'?-1:(int)number(event.b);
        if(to<0){if(from>=0)disk.fixed[from]=0;}
        else if(to<3&&(!disk.fixed[to]||from==to)){
            if(from>=0&&from!=to){disk.top[from]=disk.top[to];disk.fixed[from]=0;}
            disk.top[to]=i;disk.fixed[to]=1;
        }
        changed();return;
    }
    each(k,P_COUNT){
        if(disk.last[k]!=disk.generation+1||k==disk.top[0]||k==disk.top[1]||k==disk.top[2])continue;
        int best=-1;
        for(int j=2;j>=0;j--){
            if(disk.fixed[j])continue;
            U a=disk.top[j],b=best<0?a:disk.top[best];
            if(best<0||disk.usage[a]<disk.usage[b]||(disk.usage[a]==disk.usage[b]&&disk.last[a]<disk.last[b]))best=j;
        }
        if(best>=0&&disk.usage[k]>=disk.usage[disk.top[best]])disk.top[best]=k;
    }
}
