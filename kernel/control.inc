// Only confirmed, validated Terminal actions reach this function. The
// proposal is single-use and can never contain a script or device path.
static void openWebRequest(const char *q){
    changeTab(WEB);webMode=SEARCH_WEB;
    if(*q)requestWeb(q,SEARCH_WEB);
}
static void applyAction(void){
    if(!*proposal||channel!=HOME||picker||scroll||*draft)return;
    char cmd[220];set(cmd,proposal);*proposal=0;*hint=0;
    if(!allowedAction(cmd)||proposeAfter!=disk.serial||proposalRoom!=disk.user.roomIndex||PROPOSAL_MS-proposalTime>=120000){
        recordSecurity(RV_LOCAL,EXPIRED);post(cmd,"State changed. Ask again to review a new action.","System");return;
    }
    recordSecurity(RV_LOCAL,ACCEPTED);
    const char *arg=find(cmd," ");arg=arg?skip(arg+1):"";
    if(viewFiles(cmd)||roomCommand(cmd))return;
    if(eq(cmd,"/messages")){changeTab(MAIL);return;}
    if(fileOperation(cmd,arg)){
        char action[48]="File action ";char verb[24];write_n(verb,sizeof verb,cmd+1,arg-cmd-1);trim(verb);cat(action,verb);
        observeText(H_FILE,action,0);fileAction(cmd,arg);return;
    }
    if(eq(cmd,"/browser")||prefix(cmd,"/browse ")||prefix(cmd,"/search ")){openWebRequest(arg);return;}
    if(eq(cmd,"/stop browser")){
        if(running==3&&service(1)){webWait=0;post(cmd,report,"System");}
        else post(cmd,"Firefox was already off.","System");return;
    }
    if(eq(cmd,"/settings")){changeTab(SETTINGS);return;}
    if(eq(cmd,"/files")){changeTab(FILES);return;}
    if(eq(cmd,"/status")){systemInfo(cmd);return;}
    if(eq(cmd,"/model")){post(cmd,modelStatus(),"System");return;}
    if(eq(cmd,"/vm")){const char *reason=guestCapability();post(cmd,reason?reason:KITE_VM_READY,"System");return;}
    if(eq(cmd,"/preferences")){
        say("");each(i,P_COUNT){setting_value(i);cat(answer,"\n");}
        tag("Settings");save_turn(thread(),cmd);disk.generation++;redraw=1;return;
    }
    if(prefix(cmd,"/set ")){
        U k,v;if(parseSetting(arg,&k,&v)){
            byId("setting",k,v);say("");setting_value(k);tag("Settings");save_turn(thread(),cmd);
            disk.generation++;redraw=1;
        }
        return;
    }
    if(prefix(cmd,"/start ")){byId("start",number(arg),0);post(cmd,"Timer started.","Focus");return;}
    if(eq(cmd,"/stop")){act("stop","","");post(cmd,"Timer stopped.","Focus");return;}
    if(prefix(cmd,"/delete ")){
        U id=disk.files[file_index(arg)].id;FileHistory *history=historyFor(id,0);if(history)clear(history,sizeof *history);FileDetails *m=details(id,0);if(m)clear(m,sizeof *m);byId("remove",id,0);disk.serial++;
        post(cmd,"Removed that file from Kite Files.","Files");return;
    }
    if(prefix(cmd,"/rename ")||prefix(cmd,"/copy ")||prefix(cmd,"/append ")){
        char name[128];const char *value;
        if(!splitFields(arg,name,sizeof name,&value))return;
        Document *d=&disk.files[file_index(name)];
        if(prefix(cmd,"/copy ")){
            FileDetails *prev=details(d->id,1);store_file(value,d->content);changedFile(doc()->id);
            FileDetails *m=details(doc()->id,1);if(m&&prev){*m=*prev;m->id=doc()->id;m->flags&=~F_RUN;}touchFile(doc()->id);
        }
        else if(prefix(cmd,"/rename ")){set(d->name,value);FileDetails *m=details(d->id,0);if(m)m->flags&=~F_RUN;}
        else{FileDetails *m=details(d->id,0);if(m)m->flags&=~F_RUN;cat(d->content,"\n");cat(d->content,value);changedFile(d->id);}
        touchFile(d->id);disk.serial++;post(cmd,"Updated Kite Files.","Files");return;
    }
    act("send",cmd,"");
}
static int controlRequest(const char *q){
    if(eq(q,"/control")||eq(q,"/do")){
        post(q,"Ask Gemma to control Kite with /do followed by a request.\n"
        "/do add a task to call Sam    /do set the accent to mint\n"
        "/do /write plan.txt | Study    /do /rename plan.txt | ideas.txt\n"
        "/do /copy old | new    /do /append name | text    /do /delete name\n"
        "/do /preferences    /do /start 10    /do /stop browser\n"
        "/search question    /browse https://example.org\n"
        "Review a proposed action with F10 or dismiss it with Esc.","Kite controls");return 1;
    }
    if(prefix(q,"/search ")||prefix(q,"/browse ")){
        const char *s=skip(q+8);
        if(prefix(q,"/browse ")&&!webAddress(s))post(q,"Enter a full http or https URL.","Browser");
        else openWebRequest(s);
        return 1;
    }
    if(eq(q,"/browser")||eq(q,"open firefox")||eq(q,"open the browser")){openWebRequest("");return 1;}
    if(eq(q,"/stop browser")||eq(q,"close firefox"))q="/do /stop browser";
    if(!prefix(q,"/do "))return 0;
    if(thinking||webWait){post(q,"Wait for Gemma or choose Stop.","System");return 1;}
    const char *s=skip(q+4);
    if(*s=='/'){
        if(offer(s)){char msg[400]="Review this action\n";cat(msg,proposal);cat(msg,"\nF10 applies this action. Esc cancels.");post(q,msg,"Review");}
        else post(q,"Unsupported or incomplete request. See /control.","System");
    }else if(!e4bReady)post(q,"Gemma is offline. Use /do followed by a command from /control.","System");
    else{post(q,"Preparing a proposed action...","LLM:E4B");startReply(HOME,q);}
    return 1;
}
