// Statements update a fact even when a previous lesson closely matches it.
static int factual(const char *key,const char *value){
    int idx=exact(key);
    if(idx<0){
        if(trained!=disk.serial)train_personal();
        Features f;features(key,&f);
        each(i,disk.nlesson){
            if(f.count&&prefix(lessonAt(i)->q,"What is ")&&f.count==prototypes[i].count&&common(&f,&prototypes[i])==f.count){idx=(int)i;break;}
        }
    }
    return learn(key,value,0,idx);
}
static int statement(const char *q){
    if(prefix(q,"when i say ")){
        const char *start=skip(q+11),*split=find(start,", ");
        if(!split)split=find(start," then ");
        if(split){
            char trigger[KTEXT+1];write_n(trigger,sizeof trigger,start,split-start);trim(trigger);
            const char *value=skip(split+(*split==','?2:6));
            U id=prefix(value,"open ")?app(skip(value+5)):0;
            if(prefix(value,"reply "))value=skip(value+6);
            else if(prefix(value,"say "))value=skip(value+4);
            if(learn(trigger,id?"":value,id,-1)){say("I learned that. Try “");cat(answer,trigger);cat(answer,"”.");}
            else say(notice);
            tag("Memory");*notice=0;return 1;
        }
    }
    const char *s=q;int explicit=0;
    if(prefix(s,"remember that ")){s+=14;explicit=1;}
    else if(prefix(s,"remember ")){s+=9;explicit=1;}
    s=skip(s);
    if(prefix(s,"my name is ")){name_user(skip(s+11));return 1;}
    if(prefix(s,"call me ")){name_user(skip(s+8));return 1;}
    if((prefix(s,"i like ")||prefix(s,"i love "))&&!find(s,"?")){
        const char *thing=skip(s+7);
        char response[KTEXT+1]="You like ";cat(response,thing);
        if(learn("What do I like?",response,0,-1)){say("I’ll remember that you like ");cat(answer,thing);cat(answer,". What do you like most about it?");}
        else say(notice);
        *notice=0;tag("Memory");return 1;
    }
    const char *is=find(s," is ");if(!is)is=find(s," = ");
    if((prefix(s,"my ")||explicit)&&is&&is>s&&!find(s,"?")){
        const char *value=skip(is+(is[1]=='='?3:4));
        char subject[KTEXT+1];write_n(subject,sizeof subject,s,is-s);trim(subject);
        if(prefix(subject,"my "))subject[0]='m';
        if(prefix(value,"called ")||prefix(value,"named ")){
            value=skip(value+(prefix(value,"called ")?7:6));cat(subject,"'s name");
        }
        char key[KTEXT+1]="What is ";cat(key,subject);cat(key,"?");
        if(factual(key,value)){say("I’ll remember that. Ask me “");cat(answer,key);cat(answer,"”");}
        else say(notice);
        *notice=0;tag("Memory");return 1;
    }
    if(explicit){say("What would you like me to remember? For example, “My project is a rover.”");return 1;}
    return 0;
}
#include "settings.inc"
static void web_chat(const char *s){
    tag("Browser");
    if(eq(s,"kite://home")||eq(s,"home")){say("Enter a site address or a search. You decide whether to open it. My local model cannot see the page.");return;}
    if(eq(s,"kite://guide")){home_help();return;}
    if(eq(s,"kite://memory")){memories();return;}
    if(prefix(s,"http://")){say("Use an https:// address to open a page.");return;}
    if(find(s,"://")&&!prefix(s,"https://")){say("I can open HTTPS pages and kite://guide.");return;}
    if(prefix(s,"https://")||(!find(s," ")&&find(s,"."))){
        if(!prefix(s,"https://"))set(url,"https://");
        cat(url,s);say(url);tag("Website");
    }else{say(s);tag("Search");}
}
static int arithmetic(const char *s){
    if(prefix(s,"what is "))s+=8;
    else if(prefix(s,"what's "))s+=7;
    else if(prefix(s,"calculate "))s+=10;
    else if(prefix(s,"solve "))s+=6;
    char expr[KTEXT+1];U n=0,d=0,op=0;
    while(*s&&n<KTEXT){
        char c=*s++;
        if(c==' '){
            if(prefix(s,"plus ")){c='+';s+=5;}
            else if(prefix(s,"minus ")){c='-';s+=6;}
            else if(prefix(s,"times ")){c='*';s+=6;}
            else if(prefix(s,"divided by ")){c='/';s+=11;}
            else if(prefix(s,"multiplied by ")){c='*';s+=14;}
        }
        if(digit(c))d=1;
        else if(c=='+'||c=='-'||c=='*'||c=='/'||c=='%')op=1;
        else if(c=='x'||c=='X'){c='*';op=1;}
        else if((c=='?'||c=='=')&&!*s)break;
        else if(!white(c)&&c!='.'&&c!='('&&c!=')')return 0;
        expr[n++]=c;
    }
    if(d&&op){expr[n]=0;math_reply(expr);if(!disk.prefs[P_AUTO])tool=NONE;return 1;}
    return 0;
}
static void chat(const char *q){
    Thread *t=thread();
    int index=exact(q);
    if(index<0&&statement(q))return;
    if(index<0){
        int near=retrieve(q);
        if(near>=0){
            Features f;features(q,&f);Features *p=&prototypes[near];
            if(f.count!=p->count||common(&f,p)!=f.count)near=-1;
        }
        index=near;
    }
    if(index>=0){
        Lesson *m=lessonAt(index);
        if(m->tool)open_tool(m->tool);
        tag("Learned");
        if(*m->a)say(m->a);else{say("Opened ");cat(answer,tools[m->tool]);cat(answer,".");}
        return;
    }
    if(eq(q,"shortcuts")||eq(q,"apps")){show("shortcuts");say("Here are your shortcuts.");return;}
    if(prefix(q,"teach ")&&find(q,"=>")){correctionHelp();return;}
    if(prefix(q,"add a task ")||prefix(q,"add task ")||prefix(q,"task ")){
        const char *s=skip(q+(prefix(q,"add a task ")?11:prefix(q,"add task ")?9:5));
        if(add_task(s)){open_tool(TASKS);say("Added “");cat(answer,s);cat(answer,"” to your checklist.");}else say(notice);
        return;
    }
    if(prefix(q,"note ")||prefix(q,"take a note ")||prefix(q,"note: ")){note(skip(q+(prefix(q,"note ")?5:prefix(q,"note: ")?6:12)));return;}
    if(arithmetic(q))return;
    if(prefix(q,"write a note ")||prefix(q,"make a note ")){note(skip(q+(prefix(q,"write")?13:12)));return;}
    if(token(q,"teach")&&(token(q,"apps")||token(q,"shortcuts"))){say("Try “When I say study mode, open focus”.");return;}
    // Gemma handles open-ended conversation. Only explicit tool requests and
    // exact user lessons run before generation. No classifier on this path.
    {
        if(has_any(q,"my name|who am i|what do you call me")&&!token(q,"why")&&*disk.name){say("I call you ");cat(answer,disk.name);cat(answer,".");tag("Memory");return;}
        if(has_any(q,"open settings|show settings")||eq(q,"settings")){new_channel(SETTINGS);return;}
        if(has_any(q,"open files|show files")||eq(q,"files")){new_channel(FILES);return;}
        if(eq(q,"whatsapp")||eq(q,"browser")||eq(q,"chat")){new_channel(eq(q,"browser")?WEB:MAIL);return;}
        if(eq(q,"memory")||eq(q,"what do you remember?")){memories();return;}
        if(eq(q,"help")||eq(q,"what can you do?")){if(disk.ui.commands)home_help();else say("Ask a question, start a timer, create a note or choose Actions to design a tool.");return;}
        if(eq(q,"teach me")||eq(q,"teach")){correctionHelp();return;}
        if(eq(q,"my tasks")||eq(q,"show my tasks")||eq(q,"tasks")){task_list();return;}
        if(eq(q,"notes")||eq(q,"show my notes")){note("");return;}
        if(eq(q,"calculator")){open_tool(CALC);say("Enter an expression.");return;}
        if(eq(q,"focus")||prefix(q,"help me focus")||prefix(q,"set a timer")||prefix(q,"start a timer")||prefix(q,"i need to focus")||prefix(q,"focus for ")){
            if(disk.prefs[P_AUTO])focus(q);else say("Automatic shortcuts are off. Open Focus from Shortcuts.");return;
        }
        if((prefix(q,"pin ")||prefix(q,"unpin "))||has_any(q,"set my accent|set the accent|set focus to|change the clock|make the text larger|make the text smaller|turn off automatic shortcuts|turn on automatic shortcuts")){
            settings_chat(q);return;
        }
        tag("Uncertain");say(prefix(event.c,"LLM:")?"Waiting for Gemma…":"Gemma is unavailable. Your saved lessons and local tools are still here.");return;
    }
}
static void send_line(const char *q){
    if(!*q)return;
    if(channel==FILES){
        // Document questions are read-only, including text that resembles a command.
        if(!doc()){say("Choose New in Files to create a document.");return;}
        read_file(q,has_any(q,"summary|summarize|summarise|key points|key details|main ideas"));
        return;
    }
    Thread *t=thread();
    tag("Kite");
    if((channel==HOME||channel==CHAT||channel==SETTINGS)&&
       has_any(q,"top|tab bar|tabs|upper bar|header|topbar")&&
       has_any(q,"pin|unpin|move|add|put|drag|place|remove|reorder|customize|customise|swap|hide")&&
       (*q!='/'||prefix(q,"/pin ")||prefix(q,"/unpin "))&&
       (channel==SETTINGS||has_any(q,"bar|menu|tabs|tab|topbar|header|pin|unpin|shortcuts|notes|tasks|focus|calculator"))){
        tag("System");say("The top tabs are fixed. You can pin shortcuts to the bottom bar.");save_turn(t,q);return;
    }
    int cmd=command(q);
    if(cmd==2)return;
    if(!cmd){
        if(channel==WEB)web_chat(q);
        else if(channel==MAIL){say("WhatsApp Web needs the Firefox edition. Use /terminal to return.");return;}
        else if(channel==SETTINGS)settings_chat(q);
        else chat(q);
    }
    // A host-generated id joins a longer reply to this exact turn. Old clients
    // still have an ordinary Kite response in the same on-disk field.
    if((channel==HOME||channel==CHAT||channel==SETTINGS)&&eq(kind,"Uncertain")&&prefix(event.c,"LLM:"))tag(event.c);
    if(*answer)save_turn(t,q);
}
