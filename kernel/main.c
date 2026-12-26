#include "../security/desktop.inc"

#include "connection.inc"
static char drafts[6][KTEXT+1],fileReply[KTEXT+1],hint[160],clockstr[32];
static U caret[6],age,scroll,temporary,expires,picker,chosen,prefRow,fileRow,scrollFile;
static int redraw,editOnly;
static int progressDirty,surfaceDirty;
static U order[NQUICK],nOrder;
static U browserCaret;
static char browserBar[KTEXT+1];
static U currentTime,rtcDay;
#include "language.inc"
#include "webchat.inc"
#include "session.inc"
#include "learning.inc"
#define draft (*((channel==WEB&&webFocus==1)?&browserBar:&drafts[channel]))
#define pos (*((channel==WEB&&webFocus==1)?&browserCaret:&caret[channel]))
static Byte rtc(U index){desk->arg=index;return request(D_RTC);}
static U decodeTime(Byte v,Byte status){return (status&4)?v:(v&15)+(v>>4)*10;}
static void twoDigits(char *d,U v){d[0]='0'+v/10;d[1]='0'+v%10;}
static void readClock(void){
    Byte reg=rtc(11),raw=rtc(4);
    calendarDate=(2000+decodeTime(rtc(9),reg))*10000+decodeTime(rtc(8),reg)*100+decodeTime(rtc(7),reg);
    U h=decodeTime(raw&127,reg),m=decodeTime(rtc(2),reg);
    if(!(reg&2))h=h%12+(raw&128?12:0);
    int longForm=disk.prefs[P_CLOCK];
    set(clockstr,"00:00");twoDigits(clockstr,longForm?h:((h+11)%12+1));twoDigits(clockstr+3,m);
    if(!longForm)cat(clockstr,h>=12?" pm":" am");
    if(h<24&&m<60){
        U seconds=h*3600+m*60+decodeTime(rtc(0),reg);
        if(currentTime&&currentTime%86400>85000&&seconds<1000)rtcDay++;
        currentTime=seconds+86400*(rtcDay+1);
    }
    else currentTime=age+86400;
}
static void arrange(void){
    nOrder=0;
    each(j,NQUICK)if(disk.shortcuts[j].type){
        U i=nOrder++;
        while(i&&disk.shortcuts[order[i-1]-1].last<disk.shortcuts[j].last){order[i]=order[i-1];i--;}
        order[i]=j+1;
    }
    if(chosen>=nOrder)chosen=0;
}
#include "sites.inc"
static void act(const char *op,const char *a,const char *b){
    clear(&event,sizeof event);set(event.action,op);set(event.a,a);set(event.b,b);
    event.now=currentTime;set(event.clock,clockstr);
    U from=channel;
    int request=e4bReady&&eq(op,"send")&&(from==HOME||from==SETTINGS||from==FILES);
    if(request)set(event.c,"LLM:E4B");
    U beforeFiles=disk.nfile;
    dispatch();
    if(disk.nfile>beforeFiles)changedFile(disk.files[disk.nfile-1].id);
    if(channel==SETTINGS||eq(op,"setting"))each(n,P_PIN)if(disk.last[n]&&disk.last[n]==disk.generation&&(eq(op,"setting")||eq(op,"send"))){
        observeReference(n,P_PREF);
        char preference[96]="Adjusted ";cat(preference,names[n]);observeText(H_SETTINGS,preference,0);
    }
    if(eq(op,"star")||eq(op,"favourite"))
        observeText(H_ACTION,eq(op,"star")?"Manage favourite shortcut":"Manage favourite setting",0);

    if((channel==WEB||channel==MAIL)&&(from!=channel||!fox)){
        if(webWait){webAnswer("Stopped reading.");webAction=0;}
        if(thinking&&originTab==WEB)cancelReply();
        if((channel==MAIL)!=(webOrigin==MESSAGE_WEB)){
            *webSource=*webExcerpt=*suggested=*webIssue=0;webAction=webOffset=webHistory=0;
        }
        webOrigin=channel==MAIL?MESSAGE_WEB:READ_WEB;
        enterBrowser();webFocus=channel==MAIL?2:1;
        if(fox){
            if(!fox->width)configureSurface();
            fox->slot=activeSite;
            __atomic_store_n(&fox->target,channel==MAIL?2:1,__ATOMIC_RELEASE);
        }
        rankSearches("");
    }
    if(from==MAIL&&channel!=MAIL){autoDraft=0;clear(replyRecipient,sizeof replyRecipient);}
    if(eq(op,"send")&&channel==HOME&&prefix(a,"/write ")&&doc()){fileRow=disk.nfile-1;touchFile(doc()->id);}
    if(request)startReply(from,a);
    if(justUsed){
        temporary=justUsed;expires=age+120;
        Quick *used=&disk.shortcuts[justUsed-1];
        U native=used->type==6?tool:used->type;
        if(!skipLearning&&channel==HOME&&native>=FOCUS&&native<=CALC){
            observeQuick(native,used->arg);
            char activity[100]="";set(activity,tools[native]);
            if(native==FOCUS){cat(activity," ");numcat(activity,focus_min);cat(activity," min");}
            observeText(H_TOOL,activity,0);
            char title[190]="";set(title,tools[native]);

            pop(title,native==CALC&&*used->arg?result:native==NOTES?disk.notes:used->arg);
            windowKey=justUsed;windowType=native;windowTask=0;
            if(native==TASKS)each(t,disk.ntask)if(eq(disk.tasks[t].title,used->arg))windowTask=t;
            if(native==CALC&&used->type!=6)set(windowInput,used->arg);
            
        }
    }
    if(channel==FILES&&from!=FILES&&eq(op,"send")){fileFilter=0;}
    if(temporary&&(!disk.shortcuts[temporary-1].type||position(temporary)>=0))temporary=0;
    if(*notice)set(hint,notice);
    if(eq(sheet,"shortcuts")){arrange();picker=1;chosen=0;}
    readClock();redraw=1;
}
static void byId(const char *op,U id,int value){
    char a[16]="",b[16]="";numcat(a,id);if(value<0)set(b,"-1");else numcat(b,value);act(op,a,b);
}
#include "filelist.inc"
static void changeTab(U tab){
    if(channel==WEB&&tab!=WEB&&webOrigin==ROUTE_WEB){
        if(thinking&&originTab==WEB)cancelReply();
        if(webWait)webAnswer("Stopped before searching.");
        *webPlan=0;webOrigin=READ_WEB;
    }
    clearPageAction();suggestCommands=previewBuilt=0;popup=chatPicker=picker=scroll=weatherWindow=0;*hint=0;*proposal=0;
    if(tab==WEB)webFocus=1;
    U from=channel;
    byId("switch",tab,0);
    if(from!=channel){
        char path[76]="";set(path,channels[from]);cat(path," to ");cat(path,channels[channel]);
        observeText(H_FLOW,path,0);
    }
    if(tab==FILES)fileHome();
    if(running)trace("Kite / switched tab during user application");
}
static void draftText(const char *s){set(draft,s);pos=len(draft);redraw=1;}
static void post(const char *q,const char *a,const char *k){
    say(a);tag(k);save_turn(&disk.threads[0],q);disk.generation++;scroll=0;redraw=1;
}
static void systemInfo(const char *q){
    char msg[640]="Kite Boot  >  Kite " KITE_ARCH_NAME " kernel  >  Terminal\n";
    cat(msg,irqOK?"Kite timer active":"Polling the clock");cat(msg,"   /   ");
    cat(msg,paged?"Kite page tables":"Firmware mappings");cat(msg,"   /   ");
    cat(msg,mounted?"KFS persistent":"RAM only");cat(msg,"\n");
    if(mounted){numcat(msg,volumeSectors/2048);cat(msg," MiB personal disk    ");}
    numcat(msg,journal.count);cat(msg," / ");numcat(msg,historyBudget);cat(msg," learning records\n");
    cat(msg,running?"" KITE_GUEST_NAME " guest running":"Linux helper off");cat(msg,"   /   ");
    numcat(msg,jobCount);cat(msg," starts this boot\n");
    if(e4bReady&&desk->gpu)cat(msg,"Google Gemma 4 E4B with GPU acceleration\n");
    else
    cat(msg,e4bReady?"Google Gemma 4 E4B on CPU\n":"Gemma offline\n");
    char wifi[105];wifiSummary(wifi,sizeof wifi);cat(msg,wifi);
    if(disk.ui.commands)cat(msg,"Use /vm to check ARM virtualisation. Open Browser to start Firefox.");
    post(q,msg,"System");
}
#include "network.inc"
static int controlRequest(const char *q);
#include "desk.inc"
#include "routing.inc"
static void openPlan(U index);
static void repeat(U id){
    if(!id||id>NQUICK)return;
    Quick *r=&disk.shortcuts[id-1];if(!r->type)return;
    changeTab(HOME);
    if(r->type==8){U n=number(r->arg);if(n&&n<=N_PLAN)openPlan(n-1);return;}
    if(r->type==7){int i=file_index(r->arg);if(i>=0)openReader(i,"",0);else post("Reader","That reader was removed.","Files");return;}
    byId("quick",id,0);
    if(r->type==6)return;
    if(r->type==CALC&&*r->arg){post(r->arg,result,"Calculator");return;}
    if(r->type==FOCUS){char s[80]="Focus for ";numcat(s,focus_min);cat(s,focus_min==1?" minute":" minutes");post(s,disk.deadline>currentTime?"This timer is already running.":"Choose Start to begin this timer.","Focus");return;}
    if(r->type==5){weatherKey=id;weather(r->arg);return;}
    if(*r->arg)post(tools[r->type],r->arg,tools[r->type]);
    else if(r->type==NOTES)post("Notes",*disk.notes?disk.notes:"Add a note in Actions.","Notes");
    else if(r->type==TASKS){task_list();save_turn(thread(),"Tasks");disk.generation++;}
    else act("send","calculator","");
}
#include "control.inc"
#include "dialogs.inc"
static int personalCommand(const char *q);
static void showLibrary(int history);
#include "corrections.inc"
static void erasePrivateHistory(void);
static void lockAccount(void);
static void accountScreen(U view);
static void submit(void){
    char text[KTEXT+1];set(text,skip(draft));trim(text);if(!*text)return;
    if(channel==HOME||channel==SETTINGS){
        char words[128];normalize(text,words,sizeof words);
        if(eq(words,"wi fi")||eq(words,"wifi")||eq(words,"check wi fi")||eq(words,"check wifi")||
           eq(words,"is my wifi working")||eq(words,"is my wi fi working")||eq(words,"am i online")||
           eq(words,"show wi fi networks")||eq(words,"show wifi networks")||eq(words,"check my internet")||
           eq(words,"internet")||eq(words,"network settings")||eq(words,"show networks")||eq(words,"connect to the internet")||
           eq(words,"open wi fi")||eq(words,"open wifi")||eq(words,"wi fi settings")||eq(words,"wifi settings")||
           eq(words,"connect to wifi")||eq(words,"connect to wi fi")||eq(words,"check my wifi")||eq(words,"check my wi fi")){
            draftText("");editCounts[channel]=0;showWireless();return;
        }
    }
    if(channel==SETTINGS||channel==HOME){
        if(eq(text,"open security")||eq(text,"security settings")){draftText("");accountScreen(1);return;}
        if(eq(text,"lock my computer")||eq(text,"lock screen")){draftText("");accountScreen(1);lockAccount();return;}
    }
    if((channel==SETTINGS||channel==HOME)&&eq(text,"erase private history")){erasePrivateHistory();return;}
    if(channel==HOME&&correctReply(text))return;
    if((channel==HOME||channel==SETTINGS||channel==FILES)&&(*text!='/'||disk.ui.commands)){
        static const char *const sensitive[]={"/write ","/uninstall ","/install ","/clear","/name ","/forget ","/learning clear confirm","/learning forget ","/personal ","/linux","/vm test","/note ","/notes ","/task ","/done ","/pin ","/unpin ","/messages","/whatsapp","/chat","/open messages","/open the messages","/open whatsapp","/open chat","open the messages","open messages","open whatsapp","open chat","add a task ","add task ","task ","note ","note: ","take a note ","write a note ","make a note ","my name is ","call me "};
        int gate=eq(text,"clear");
        each(i,sizeof sensitive/sizeof *sensitive)if(prefix(text,sensitive[i]))gate=1;
        if(gate&&!review(RV_LOCAL,text,"Apply this request in Kite",0))return;
    }
    if(!disk.ui.commands&&text[0]=='/'){
        set(hint,"Describe what you want in your own words.");
        if(channel==FILES)set(fileUI,hint);
        redraw=1;return;
    }
    if(thinking&&(!prefix(text,"/")||prefix(text,"/ask")||channel==FILES)){
        set(hint,"Wait for Gemma or choose Stop.");redraw=1;return;
    }
    if(thinking&&eq(text,"/clear")&&originTab==channel)cancelReply();
    if(channel==SETTINGS)*settingsReply=0;
    // A new request permits another suggestion after an earlier dismissal.
    // It never opens a chooser or changes the interface by itself.
    if((channel==SETTINGS||(channel==HOME&&!doc()))&&!habits.paused&&disk.ui.commandDecision==COMMAND_DECLINED&&
        !privateText(text)&&commandPreference(text)>0)disk.ui.commandDecision=COMMAND_UNDECIDED;
    if(channel==HOME||channel==SETTINGS||channel==FILES)
        observeText(channel==HOME&&doc()?H_FILE:channel,text,editCounts[channel]);
    editCounts[channel]=0;
    draftText("");*hint=0;scroll=0;redraw=1;
    if(channel==FILES){
        if(viewFiles(text)){set(fileAsk,text);chatScroll=0;return;}
        if(prefix(text,"/")&&!eq(text,"/terminal")&&!eq(text,"/inspect")&&!prefix(text,"/ask ")){
            changeTab(HOME);draftText(text);submit();return;
        }
        if(!prefix(text,"/ask ")&&(prefix(text,"create ")||prefix(text,"move ")||prefix(text,"download ")||prefix(text,"delete ")||prefix(text,"rename ")||prefix(text,"edit ")||prefix(text,"append ")||prefix(text,"copy ")||prefix(text,"share ")||prefix(text,"make a folder "))){
            askToAct(text,0);return;
        }
        if(eq(text,"/terminal")){changeTab(HOME);return;}
        if(!filePreview||!fileCount||filePreview!=attachment){set(fileReply,"Select a document to ask about it, or choose New to create one.");return;}
        if(doc()){set(fileAsk,text);chatScroll=0;fileQuestion(doc()->id,text);observeReference(doc()->id,P_DOC);}
        if(eq(text,"/inspect")&&doc())inspectText(doc()->content,fileReply,sizeof fileReply);
        else{act("send",text,"");if(!thinking)set(fileReply,answer);}
        if(!thinking&&doc())rememberFileAnswer(doc()->id,fileReply,0);
        return;
    }
    if(channel==HOME){
        *proposal=0;suggestCommands=0;
        if(eq(text,"actions")||eq(text,"help")){openActions();return;}
        if(eq(text,"personalise")||eq(text,"personalize")){personalise();return;}
        if(eq(text,"show my lessons")||eq(text,"memory")||eq(text,"memories")||eq(text,"learning history")||
           eq(text,"show my learning history")||eq(text,"what do you remember?")){showLibrary(1);return;}
        if(eq(text,"new chat")){switchRoom(disk.user.roomCount);return;}
        if(eq(text,"detach file")){attachment=terminalFile=0;set(hint,"File detached.");return;}
        if(disk.ui.commands&&eq(text,"disable commands")){offerCommands();return;}
        if(*text!='/'&&!doc()&&has_any(text,"build a tool|build me a tool|design a tool|create a tool|make a tool|make me a tool|make a tracker|create a tracker|plan a tool|build an app|create an app|make an app")){
            askToAct(text,1);return;
        }
        if(prefix(text,"/learning "))dropIdea();
        if(personalCommand(text)||roomCommand(text)||advancedCommand(text)||controlRequest(text))return;
        if(!thread()->count&&*text!='/'){set(disk.user.title[disk.user.roomIndex],text);disk.generation++;}
        if(prefix(text,"/weather ")||(*text!='/'&&find(text,"weather in ")&&!prefix(text,"search ")&&!prefix(text,"look online ")&&!has_any(text,"only in terminal|offline only|no web|don't search|do not search"))){
            const char *place=find(text,"weather in ");
            act("weather",text,skip(place?place+11:text+9));weatherKey=justUsed;weather(text);return;
        }
        if(routeRequest(text))return;
        if(!thinking&&e4bReady&&*text!='/'&&has_any(text,"make a folder|create a file|rename the file|download the file|delete the file|move the file|set my accent|set the accent|change my theme|change the theme|open the website|close the browser")){
            askToAct(text,0);return;
        }
        if(eq(text,"/model")){post(text,modelStatus(),"System");return;}
        if(eq(text,"/status")){systemInfo(text);return;}
        if(eq(text,"/vm")){
            const char *why=guestCapability();
            post(text,why?why:KITE_VM_READY,"System");return;
        }
        if(eq(text,"/vm test")){
            if(running)post(text,"F8 stops the current VM.","System");
            else post(text,guestCpuTest(),"System");
            return;
        }
        if(eq(text,"/linux64")||eq(text,"/linux test")){
            const char *msg=launch64();post(text,msg,"System");return;
        }
        if(eq(text,"/inspect")||prefix(text,"/inspect ")){
            const char *s=skip(text+8);char out[200];
            if(!*s&&doc())s=doc()->content;
            if(!*s)set(out,"Enter /inspect followed by text or attach a file.");
            else inspectText(s,out,sizeof out);
            post(text,out,"Kite");return;
        }
        if(eq(text,"/start")){byId("start",focus_min,0);post(text,"Timer running. Use /stop to finish early.","Focus");return;}
        if(eq(text,"/stop")){act("stop","","");post(text,"Timer stopped.","Focus");return;}

        if(eq(text,"/pwd")||(disk.ui.commands&&eq(text,"pwd"))){post(text,"/home/files","Files");return;}
        if(eq(text,"/ls /")){post(text,"/home/files    /system    /memory","Files");return;}
        if(eq(text,"/ls /system")){post(text,"Kite Boot and kernel    " KITE_BOOT_NAME,"Files");return;}
        if(eq(text,"/files")){changeTab(FILES);return;}
        if(running)trace("Kite / native command during application");
    }
    act("send",text,"");
    if(channel==SETTINGS&&*answer&&!*settingsReply)set(hint,answer);
}
static U prefAt(U index){
    if(index<3)return disk.top[index];
    U n=3;each(i,P_COUNT)if(i!=disk.top[0]&&i!=disk.top[1]&&i!=disk.top[2]){
        if(n++==index)return i;
    }
    return 0;
}
static void adjust(int sign){
    U i=prefAt(prefRow),v=disk.prefs[i];
    if(i==P_NAME){draftText("Call me ");return;}
    if(i==P_PIN){arrange();chosen=0;picker=1;redraw=1;return;}
    if(i==P_MIN)v=(v+179+sign)%180+1;
    else{U n=0;while(n<4&&options[i][n])n++;v=(v+n+sign)%n;}
    byId("setting",i,v);
    each(j,P_COUNT)if(prefAt(j)==i){prefRow=j;break;}
}
#include "personal.inc"
#include "display.inc"
static void erasePrivateHistory(void){
    if(!review(RV_ERASE,"Erase chats, learning history, saved answers and automatic tools?",
        "Both Kite recovery copies will be refreshed. Files, notes, tasks, manual tools and independent backups remain. Learning will pause.",0))return;
    if(thinking||webWait||netTask||running){set(hint,"Close Firefox and finish active requests first.");return;}
    clearLearning();clear(disk.lessons,sizeof disk.lessons);clear(disk.extended,sizeof disk.extended);
    disk.nlesson=0;train_personal();clear(disk.name,sizeof disk.name);
    clear(disk.threads,sizeof disk.threads);clear(disk.user.rooms,sizeof disk.user.rooms);
    clear(disk.user.title,sizeof disk.user.title);set(disk.user.title[0],"First conversation");
    disk.user.roomCount=1;disk.user.roomIndex=0;
    each(i,NFILE)clear(&disk.profile.file[i].latest,sizeof(Turn));
    clear(&spareChat,sizeof spareChat);clear(&browserMessages,sizeof browserMessages);
    clear(&phoneMessages,sizeof phoneMessages);clear(sites,sizeof sites);resetSites();
    clear(drafts,sizeof drafts);clear(caret,sizeof caret);clear(pasteText,sizeof pasteText);
    clear(fileReply,sizeof fileReply);clear(fileAsk,sizeof fileAsk);
    clear(settingsReply,sizeof settingsReply);clear(webExcerpt,sizeof webExcerpt);
    clear(pageCopy,sizeof pageCopy);clear(webSource,sizeof webSource);
    clear(browserBar,sizeof browserBar);browserCaret=0;
    *answer=*proposal=0;disk.serial++;disk.generation++;refreshCopies=1;
    changeTab(SETTINGS);set(hint,"Conversation and learning history cleared. Learning paused.");
}
#include "../security/replay.inc"
#include "../security/account.inc"
static int mouseClick(void){
    U x=mx,y=my;
    if(channel==HOME&&chatPicker&&y>=56){
        if(x>=left&&x<=left+width&&y>=145&&y<145+disk.user.roomCount*55)switchRoom((y-145)/55);
        else chatPicker=0;return 0;
    }
    if(y<56){
        if(x>=12&&x<12+5*tabWidth())changeTab(tabs[(x-12)/tabWidth()]);
        else if(x>=historyLeft()&&x<w-9)showHistory();
    }else if(channel==HOME&&!popup&&!picker&&toolButtons&&y>=toolButtons&&y<toolButtons+36&&thread()->count){
        Turn *latest=thread()->turns+thread()->count-1;
        if(!actionableTool(latest))return 0;
        if(eq(latest->kind,"Tool ready")){
            if(x>=left+108&&x<left+262)showLibrary(0);
        }else if(x>=left+108&&x<left+254)return F1+9;
        else if(x>=left+264&&x<left+379)return 27;
        else if(suggestCommands&&x>=left+389&&x<left+583)offerCommands();
    }else if(channel==HOME&&!popup&&!picker&&y>=70&&y<112&&x>=left+width-505&&x<left+width-390){
        openActions();
    }else if(!popup&&!picker&&y>=compose-40&&y<compose&&x>=left&&x<left+width&&(channel==HOME||channel==SETTINGS)){
        if(channel==HOME&&*proposal){
            if(x>=left+width-154)return F1+9;
            if(x>=left+width-274)return 27;
            if(suggestCommands&&x<left+200)offerCommands();
        }else if(thinking&&!chatStopping()&&x>=left+width-110)return F1+8;
        else if(channel==HOME&&suggestCommands&&!previewBuilt){
            if(x>=left+width-195)commandChoice(1);
            else if(x>=left+width-320)commandChoice(0);
        }
        else if(channel==HOME&&temporary&&!previewBuilt&&!*hint&&!running&&!thinking)repeat(temporary);
    }else if(channel==HOME&&!popup&&!picker&&y>=70&&y<112&&x>=left+width-380&&x<left+width-249){showLibrary(0);
    }else if(channel==HOME&&!popup&&!picker&&y<112&&x>=left+width-242&&x<left+width){
        if(x>=left+width-116)switchRoom(disk.user.roomCount);else {chatPicker=1;chatChoice=disk.user.roomIndex;popup=0;}
    }else if(y>=h-62){
        if(x>=shortcutStart()&&x<chipsStart())return F1+6;
        U X=chipsStart(),cw=chipWidth();
        if(x>=X&&cw&&(x-X)/cw<nshown&&shown[(x-X)/cw])repeat(shown[(x-X)/cw]);
    }else if(popup){windowClick(x,y);return 0;}
    else if(picker&&y>=173&&y<compose-30){
        U rows=(compose-204)/34,start=chosen>=rows?chosen-rows+1:0;
        U i=start+(y-173)/34;if(i<nOrder){chosen=i;if(x<left+54){
            startDialog(D_SHORTCUT,"Favourite shortcut","","","");form.item=order[i];
        }else repeat(order[i]);}
    }else if((channel==WEB||channel==MAIL)&&!picker)return webClick(x,y);
    else if(channel==FILES&&!picker){fileClick(x,y);return 0;}
    else if(picker&&x>=left+width-120&&y<125){picker=0;return 0;}
    else if(!picker&&y>=compose+10&&y<compose+46&&chatStopping()&&x>=composerStopX()&&x<composerStopX()+74)return F1+8;
    else if(!picker&&y>=compose+10&&y<compose+46&&x>=composerSendX()&&x<composerSendX()+36)return 13;
    else if(channel==SETTINGS){
        if(y>=61&&y<97&&x>=wirelessX()-135&&x<wirelessX()-10){accountScreen(SECURITY_PANEL);return 0;}
        if(y>=61&&y<97&&x>=wirelessX()&&x<wirelessX()+146){showWireless();return 0;}
        if(commandSettingVisible()&&y>=61&&y<97&&x>=left+width-213&&x<left+width){
            commandChoice(!disk.ui.commands);return 0;
        }
        if(*settingsReply&&y>=compose-(compose>540?212:167)){*settingsReply=0;return 0;}
        U step=(compose-195)/9;if(step>39)step=39;
        each(j,P_COUNT){U t=103+j*step+(j>=3?37:0);if(y>=t&&y<t+step){prefRow=j;
            if(x>=left&&x<left+34){startDialog(D_PREF,"Favourite setting","","","");form.item=prefAt(j);}
            else if(x>=left+width/2&&x<left+width)adjust(x>=left+width-55&&x<left+width-27?-1:1);break;}}
    }else if(!disk.threads[0].count&&channel==HOME&&disk.prefs[P_TIPS]&&x>=(w-630)/2&&x<(w+630)/2){
        U t=introY()+117;
        if(y>=t&&y<t+180){U j=(y-t)/62;if(!j){showHistory();return 0;}if(j==1)act("send","Help me focus for 15 minutes","");else openActions();}
    }
    return 0;
}
static void keyPress(int k){
    if(k!=RELEASE)lastActivity=milliseconds();
    if(accountView){securityInput(k);return;}
    if(pendingReview.kind){reviewInput(k);return;}
    stopIdle();
    if(form.type==D_JOIN&&k!=CLICK&&k!=RELEASE){
        formInput(k);return;
    }
    if(k==RELEASE){
        if(webDragging&&ww&&wh){
            U x=mx<(I)wx?0:mx>=(I)(wx+ww)?ww-1:mx-wx;
            U y=my<(I)wy?0:my>=(I)(wy+wh)?wh-1:my-wy;
            foxEvent(FOX_RELEASE,x*surfaceW/ww,y*surfaceH/wh);
        }
        webDragging=0;return;
    }
    if(k==WHEEL_UP||k==WHEEL_DOWN){
        if(form.type)return;
        if((channel==WEB||channel==MAIL)&&!picker&&!popup){
            if(mx<(I)splitWeb)foxEvent(FOX_WHEEL,k==WHEEL_UP,0);
            else{if(k==WHEEL_UP)webOffset=webOffset>2?webOffset-3:0;else if(webOffset<64)webOffset+=3;redraw=1;}
            return;
        }
        k=k==WHEEL_UP?UP:DOWN;
    }
    if(form.type){if(k==CLICK)formClick(mx,my);else formInput(k);return;}
    if(k==CLICK){k=mouseClick();redraw=1;if(!k)return;}
    if(k>=F1&&k<F1+5){changeTab(tabs[k-F1]);scrollFile=0;return;}
    if(channel==HOME&&chatPicker){
        if(k==27)chatPicker=0;
        if(k==UP&&chatChoice)chatChoice--;if(k==DOWN&&chatChoice+1<disk.user.roomCount)chatChoice++;
        if(k==13)switchRoom(chatChoice);
        if(k>='1'&&k<='4'&&k-'1'<disk.user.roomCount)switchRoom(k-'1');
        redraw=1;return;
    }
    if(channel==HOME&&!popup&&k==25){showLibrary(0);return;}
    if(channel==HOME&&k==14){switchRoom(disk.user.roomCount);return;}
    if(popup&&windowKeypress(k))return;
    if(previewBuilt&&k==F1+9){deployPreview();redraw=1;return;}
    if(previewBuilt&&(k==27||k<128||k==UP||k==DOWN||k==F1+6)){previewBuilt=0;if(k==27){suggestCommands=0;post("","I dismissed the suggestion. No tool was saved.","System");return;}}
    if(k==F1+9&&channel==HOME&&!picker){applyAction();redraw=1;return;}
    if(*proposal&&(k==27||k<128||k==UP||k==DOWN||k==F1+6)){*proposal=0;if(k==27){post("Review","Cancelled. No changes made.","System");return;}}
    if((channel==WEB||channel==MAIL)&&!picker&&k<F1&&webKey(k))return;
    if(k==9){each(i,5)if(channel==tabs[i]){changeTab(tabs[(i+1)%5]);break;}return;}
    if(k==F1+5){showHistory();return;}
    if(k==F1+6){popup=0;picker=!picker;chosen=0;arrange();*hint=0;redraw=1;return;}
    if(k==F1+8){if(webWait)webAnswer("Stopped reading.");cancelReply();*hint=0;redraw=1;return;}
    if(k==F1+7){
        if(running==3){
            if(thinking&&originTab==WEB)cancelReply();
            webWait=0;webFocus=1;webMode=SEARCH_WEB;
            resetSites();
            clear(&browserMessages,sizeof browserMessages);clear(&phoneMessages,sizeof phoneMessages);
            clear(webLinks,sizeof webLinks);clear(pageCopy,sizeof pageCopy);*currentLink=*chatDraft=0;
            webAction=autoDraft=latestMessage=0;*drafts[MAIL]=0;caret[MAIL]=0;
            *webSource=*webExcerpt=*webIssue=*webQuestion=*suggested=0;*drafts[WEB]=0;caret[WEB]=0;
        }
        if(service(1))post("Linux helper",report,"System");return;
    }
    if(channel==FILES&&!picker&&fileKeypress(k))return;
    if(k==22&&*pasteText&&channel!=MAIL&&channel!=WEB){cat(draft,pasteText);pos=len(draft);redraw=1;return;}
    if(k==27){if(channel==SETTINGS&&*settingsReply)*settingsReply=0;else if(picker)picker=0;else if(*draft)draftText("");else if(*fileReply)*fileReply=0;else temporary=0;*hint=0;redraw=1;return;}
    if(picker){
        redraw=1;*hint=0;if(!nOrder)return;
        if(k==UP&&chosen)chosen--;
        else if(k==DOWN&&chosen+1<nOrder)chosen++;
        else if(k==13)repeat(order[chosen]);
        else if(k>='0'&&k<='7')byId("star",order[chosen],k-'1');
        return;
    }

    if(k==PGUP||k==PGDN){scrollFile=k==PGDN?scrollFile+4:scrollFile>=4?scrollFile-4:0;redraw=1;return;}
    if(channel==SETTINGS&&!*draft){
        if(k==UP||k==DOWN||k==RIGHT||k==LEFT||k==13)*settingsReply=0;
        if(k==UP||k==DOWN){prefRow=(prefRow+(k==UP?P_COUNT-1:1))%P_COUNT;redraw=1;return;}
        if(k==LEFT||k==RIGHT||k==13){adjust(k==LEFT?-1:1);return;}
        if(k>='0'&&k<='3'){
            int dest=k-'1';U i=prefAt(prefRow);
            if(dest>=0&&disk.fixed[dest]&&disk.top[dest]!=i){set(hint,"Release the favourite in that spot first.");redraw=1;return;}
            byId("favourite",i,dest);if(dest>=0)prefRow=dest;return;
        }
    }
    if(k==UP||k==DOWN){
        if(channel==FILES&&fileCount){
            selectRow((fileCursor+(k==UP?fileCount-1:1))%fileCount,1);
        }else if(channel==HOME&&thread()->count){
            if(k==UP&&scroll+1<thread()->count)scroll++;
            if(k==DOWN&&scroll)scroll--;
        }
        scrollFile=0;redraw=1;return;
    }
    if(k==13){scrollFile=0;submit();return;}
    U n=len(draft);
    if((k==8||k==DELETEKEY)&&!habits.paused)editCounts[channel]++;
    if(k==LEFT&&pos)pos--;else if(k==RIGHT&&pos<n)pos++;
    else if(k==HOMEKEY||k==1)pos=0;else if(k==ENDKEY||k==5)pos=n;
    else if(k==21)draftText("");
    else if(k==8&&pos){pos--;move_left(draft+pos,draft+pos+1,n-pos);}
    else if(k==DELETEKEY&&pos<n)move_left(draft+pos,draft+pos+1,n-pos);
    else if(k>=32&&k<127&&n<KTEXT){
        // One availability hint, without key values or draft contents.
        if(channel==HOME&&!n&&gpuDisplay){
            KGQueue *display=(void*)KG_UI_VA;
            __atomic_store_n(&display->prepare,1,__ATOMIC_RELEASE);
        }
        for(U j=n+1;j>pos;j--)draft[j]=draft[j-1];draft[pos++]=k;
    }
    if(channel==WEB||channel==MAIL){if(webFocus==1)rankSearches(draft);*webIssue=0;redraw=1;}else editOnly=1;
}
static U savedCursor[32*42],oldX,oldY,visible;
static void pointer(int showIt){
    if(!showIt&&!visible)return;
    if(showIt&&!mouseSeen)return;
    if(showIt){oldX=mx*density;oldY=my*density;}
    U dx=16*density,dy=21*density;
    each(j,dy)each(i,dx)if(oldX+i<io.width&&oldY+j<io.height){
        U *pixel=io.fb+(oldY+j)*io.pitch+oldX+i;
        if(showIt)savedCursor[j*dx+i]=*pixel;
        else *pixel=savedCursor[j*dx+i];
    }
    if(showIt)sprite(mx,my,16,21,density==2?mouseBits2:mouseBits1);
    visible=showIt;
}
static void initDesktop(Platform *platform){
    desktopSetup();initWireless();
    protectedSession=desk->encrypted;
    if(desk->locked){
        accountScreen(SIGN_IN);trace("Kite / sign-in required");
        while(accountView){
            if(redraw||mouseMoved){pointer(0);if(redraw)securityView();pointer(1);mouseMoved=0;}
            int k=readKey();if(k)securityInput(k);else idleCPU();
        }
        pointer(0);redraw=1;
    }
    lastActivity=milliseconds();
    setHistoryBudget(mounted?volumeSectors:0);
    trace(poolBase?"07 Kite / application memory available":"07 Kite / no application memory");
    boot(0);initialisePersonal();languageInit();disk.deadline=0;readClock();act("init","","");commitDisk();draw();
    trace("08 Kite / Terminal ready, Linux OFF");
}
void kite_main(Platform *platform){
    initDesktop(platform);
    for(;;){
        if(protectedSession&&accountView!=SIGN_IN&&milliseconds()>=lastActivity+300000)lockAccount();
        if(accountView==SIGN_IN){
            int k=readKey();if(k)securityInput(k);
            if(redraw||mouseMoved){pointer(0);if(redraw&&accountView)securityView();pointer(1);mouseMoved=0;}
            if(!k)idleCPU();continue;
        }
        U now=milliseconds()/1000;
        if(age!=now){
            age=now;if(countTimers(currentTime)||(popup&&windowType==FOCUS))redraw=1;U prev=currentTime;readClock();
            if(currentTime/60!=prev/60)redraw=1;
            if(expires&&age>=expires){temporary=expires=0;redraw=1;}
            U ended=expireTimers(currentTime);if(ended){*hint=0;numcat(hint,ended);cat(hint," minute focus complete.");redraw=1;}
        }
        for(int i=0;i<32;i++){int k=readKey();if(!k)break;keyPress(k);}
        if(mouseMoved){stopIdle();lastActivity=milliseconds();}
        if(accountView==SIGN_IN)continue;
        if(fox&&!accountView&&!pendingReview.kind&&!popup&&!form.type&&(channel==WEB||channel==MAIL)&&mouseMoved&&!picker&&ww&&wh&&mx>=(I)wx&&my>=(I)wy&&mx<(I)(wx+ww)&&my<(I)(wy+wh))
            foxEvent(FOX_MOTION,(mx-wx)*surfaceW/ww,(my-wy)*surfaceH/wh);
        if(form.type==D_WIRELESS||form.type==D_NETWORKS||form.type==D_JOIN)connectionTick();
        if(pendingReview.kind&&!reviewCurrent(&pendingReview))finishReview(0);
        if(!accountView&&!pendingReview.kind){webTick();networkTick();announcePlan();}
        if(!redraw&&(progressDirty||surfaceDirty)){
            pointer(0);
            if(!accountView&&!pendingReview.kind&&!popup&&!form.type&&!picker){
                if(surfaceDirty&&fox&&(channel==WEB||channel==MAIL)&&displayTab==(channel==WEB?1:2)&&ww&&wh){
                    foxLastFrame=__atomic_load_n(&fox->paint,__ATOMIC_ACQUIRE);
                    drawGuestSurface(fox->page&1);
                }
                if(progressDirty&&thinking){
                    if(channel==WEB||channel==MAIL){
                        if(!*webIssue){
                            U tx=splitWeb+16,py=h-62-(channel==MAIL?176:135);
                            paint(tx,py,w-tx-16,24,bar);
                            typeset(tx,py,progressNote,accent,bar,1,w-tx-16);
                        }
                    }else if(channel!=FILES&&!*hint&&!*proposal&&!previewBuilt){
                        paint(left,compose-39,width-116,33,bg);
                        label(left,compose-34,progressNote,accent,bg,1,(width-116)/10);
                    }
                }
            }
            pointer(1);
        }
        progressDirty=surfaceDirty=0;
        if(redraw||editOnly||mouseMoved){
            pointer(0);if(redraw||editOnly){if(accountView)securityView();else draw();}pointer(1);mouseMoved=0;
            commitDisk();
        }
        if(running){if(service(0))post("Linux helper",report,"System");}
        if(thinking)languageStep();
        else if(pendingReview.kind||accountView)idleCPU();
        else if(!idleDesign()&&(!running||(io.testBrowser&&running==3)))idleCPU();
    }
}

