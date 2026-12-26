// Shared controls for native temporary windows. Only the optional link
// action leaves this window to visit a site.
static U px,py,pw,ph;
static void closePopup(void){popup=windowPin=weatherWindow=0;redraw=1;}
static const char *readerBody(void){
    each(i,disk.nfile)if(disk.files[i].id==readerId)return disk.files[i].content;
    return popBody;
}
static void windowEdit(char c){
    U n=len(windowInput);
    if(c==8&&n)windowInput[n-1]=0;
    else if(c>=32&&c<127&&n+1<sizeof windowInput){windowInput[n]=c;windowInput[n+1]=0;}
    redraw=1;
}
static void windowSubmit(void){
    *windowStatus=0;redraw=1;
    if(windowType==5){
        if(netTask){set(windowStatus,"Currently checking the forecast.");return;}
        char q[400];set(q,weatherRequest);weather(q);return;
    }
    if(windowType==7){
        if(*windowURL){char link[310];set(link,windowURL);closePopup();openWebRequest(link);}
        else {closePopup();changeTab(FILES);revealFile(readerId);}
        return;
    }
    if(windowType==FOCUS){
        if(disk.deadline>currentTime){act("stop","","");set(windowStatus,"Timer stopped.");}
        else {byId("start",focus_min,0);set(windowStatus,"Timer running. Close this window to keep working.");}
        return;
    }
    if(!*windowInput&&windowType==TASKS&&windowTask<disk.ntask){byId("check",windowTask,0);return;}
    if(!*windowInput)return;
    char arg[280]="";set(arg,windowType==CALC?"/calc ":windowType==NOTES?"/note ":"/task ");cat(arg,windowInput);
    act("send",arg,"");
    if(windowType==CALC)set(popBody,result);
    else if(windowType==TASKS){if(disk.ntask)windowTask=disk.ntask-1;*windowInput=0;}
    else if(windowType==NOTES){*windowInput=0;windowLine=0;}
}
static void windowStar(U n){
    if(!windowKey||n>7)return;
    byId("star",windowKey,n?(int)n-1:-1);windowPin=0;
    if(*notice)set(windowStatus,notice);
    else set(windowStatus,n?"Favourite saved in that position.":"Favourite released.");
}
#include "panels.inc"
static int windowKeypress(int k){
    if(k==27){if(windowPin)windowPin=0;else closePopup();redraw=1;return 1;}
    if(windowKey&&(k==F1+6||k==6)){windowPin=!windowPin;redraw=1;return 1;}
    if(k>=F1){if(k==F1+5)closePopup();return 0;}
    if(windowPin){if(k>='0'&&k<='7')windowStar(k-'0');return 1;}
    if(windowType>=READING_WINDOW){panelKey(k);return 1;}
    if(k==13){windowSubmit();return 1;}
    if(disk.ui.commands&&k=='/'&&!*windowInput&&windowType!=CALC){closePopup();return 0;}
    if(k==UP||k==DOWN||k==PGUP||k==PGDN){
        int delta=k==UP||k==PGUP?-1:1;
        if(windowType==FOCUS&&!disk.deadline)selectFocus((focus_min+179+delta)%180+1);
        else if(windowType==TASKS&&disk.ntask)windowTask=(windowTask+disk.ntask+delta)%disk.ntask;
        else if(delta>0)windowLine+=3;else windowLine=windowLine>=3?windowLine-3:0;
        redraw=1;return 1;
    }
    if(windowType==NOTES||windowType==CALC||windowType==TASKS){
        if(k==21)*windowInput=0;else if(k<127)windowEdit(k);redraw=1;return 1;
    }
    if(k>=32&&k<127){closePopup();return 0;}
    return 1;
}
static void popupView(void){
    if(windowType>=READING_WINDOW){panelView();return;}
    pw=580;ph=354;px=(w-pw)/2;py=(h-ph)/2-10;
    U x=px+24,y=py+76,end=px+pw;
    dialogFrame(px,py,pw,ph);
    icon(px+20,py+20,toolMark(windowType),accent);bold(px+49,py+17,popLabel,ink,card,pw-275);
    int slot=position(windowKey);int star=slot>=0&&disk.protect[slot];
    if(windowKey)pill(end-203,py+10,134,star?"* Favourited":"+ Favourite",star||windowPin);
    pill(end-55,py+10,38,"x",0);
    const char *action="Close";
    if(windowType==FOCUS){
        U seconds=disk.deadline>currentTime?disk.deadline-currentTime:focus_min*60;
        char t[30]="";if(seconds<600)cat(t,"0");numcat(t,seconds/60);cat(t,":");if(seconds%60<10)cat(t,"0");numcat(t,seconds%60);
        centre(px,y+18,pw,t,ink,2);
        centre(px,y+87,pw,disk.deadline?"Focus session in progress":"Set your focus time in minutes",muted,7);
        if(!disk.deadline){pill(x+92,y+19,55,"-",0);pill(x+376,y+19,55,"+",0);}
        char cap[80]="";numcat(cap,focus_min);cat(cap," minute timer     /     ");numcat(cap,countTimers(currentTime));cat(cap," running");
        centre(px,y+132,pw,cap,accent,4);
        action=disk.deadline?"Stop":"Start timer";
    }else if(windowType==5){
        const char *line=find(popBody,"\n"),*source=line?find(line+1,"\n"):0;
        if(line&&source){
            char title[190],conditions[200];
            write_n(title,sizeof title,popBody,line-popBody);
            write_n(conditions,sizeof conditions,line+1,source-line-1);
            typeset(x,y,title,ink,card,3,pw-48);
            const char *split=find(conditions,"   /   ");
            if(split){conditions[split-conditions]=0;typeset(x,y+96,split+7,muted,card,1,pw-48);}
            typeset(x,y+40,conditions,accent,card,2,pw-45);
            typeset(x,y+142,source+1,muted,card,1,pw-45);
        }else{
            typeset(x,y,weatherRequest,muted,card,1,pw-48);
            wrap(x,y+42,52,5,popBody,ink,card,1,0);
        }
        action=netTask?"Checking...":"Refresh";
    }else if(windowType==CALC){
        inputLine(x,y,pw-48,windowInput,len(windowInput),"Type a calculation",1);
        typeset(x,y+63,popBody,ink,card,2,pw-48);
        each(i,6){const char *const key[]={"+","-","*","/","(",")"};pill(x+56*i,y+132,49,key[i],0);}
        pill(x+408,y+132,122,"Clear",0);action="Calculate";
    }else if(windowType==TASKS||windowType==NOTES){
        if(windowType==TASKS){
            U first=windowTask>=4?windowTask-3:0;
            for(U j=first;j<disk.ntask&&j<first+4;j++){
                U top=y+31*(j-first);
                if(j==windowTask)box(x-6,top,pw-38,29,border);
                U paper=j==windowTask?border:card;
                icon(x,top+5,disk.tasks[j].done?ICO_CHECK:ICO_CIRCLE,accent);
                typeset(x+39,top+3,disk.tasks[j].title,disk.tasks[j].done?soft:ink,paper,1,pw-100);
            }
            if(!disk.ntask)txt(x,y,"Your checklist is empty.",muted,card);
        }else wrap(x,y,52,5,*disk.notes?disk.notes:"No notes yet.",ink,card,1,windowLine);
        inputLine(x,y+133,pw-48,windowInput,len(windowInput),windowType==TASKS?"Add a task":"Write a new note",1);
        action=windowType==NOTES?"Save note":*windowInput?"Add task":"Toggle task";
    }else wrap(x,y,52,7,popBody,ink,card,1,0);
    if(windowPin){
        box(px+13,py+ph-88,pw-26,78,bar);
        txt(x,py+ph-84,"Keep this shortcut in a fixed spot",muted,bar);
        each(i,7){char num[]="1";num[0]+=i;pill(x+i*55,py+ph-54,48,num,slot==(int)i);}
        pill(end-153,py+ph-54,128,"Release",0);
    }else{
        const char *help=windowType==5?"Local time at this location":!disk.ui.commands?"":windowType==7||windowType==NOTES?"Up / down to read     Esc closes":"Enter to apply     Esc closes";
        typeset(x,py+ph-49,*windowStatus?windowStatus:help,soft,card,1,pw-212);
        pill(end-174,py+ph-57,150,action,1);
    }
}
static void windowClick(U x,U y){
    if(x<px||x>=px+pw||y<py||y>=py+ph){closePopup();return;}
    x-=px;y-=py;redraw=1;
    if(y<58){if(x>pw-62)closePopup();else if(x>pw-210&&windowKey)windowPin=!windowPin;return;}
    if(windowType>=READING_WINDOW){panelClick(x+px,y+py);return;}
    if(y>=ph-58){
        if(windowPin){if(x>=24&&x<409)windowStar((x-24)/55+1);else if(x>=pw-160)windowStar(0);}
        else if(x>=pw-180){if(!windowType)closePopup();else windowSubmit();}return;
    }
    if(windowPin)return;
    if(windowType==TASKS&&y>=76&&y<200){
        U index=(windowTask>=4?windowTask-3:0)+(y-76)/31;
        if(index<disk.ntask){windowTask=index;byId("check",index,0);}
    }
    if(windowType==CALC&&y>=208&&y<246){
        if(x>=24&&x<360)windowEdit("+-*/()"[(x-24)/56]);
        else if(x>430){*windowInput=*popBody=0;}
    }
    if(windowType==FOCUS&&!disk.deadline&&y>=94&&y<=133){
        if(x>=114&&x<175&&focus_min>1)selectFocus(focus_min-1);
        if(x>=398&&x<460&&focus_min<180)selectFocus(focus_min+1);
    }
}
