
#include "raster.h"
static U bg,accent,bar=0x10121c,card=0x1d1f2b,border=0x2b2d3a,ink=0xf8f6fc,muted=0xb1b3c9,soft=0x989cb6;
static U w,h,left,width,compose;
static U shown[9],nshown;
#include "style.inc"
static const U tabs[]={HOME,WEB,MAIL,SETTINGS,FILES};
static U tabWidth(void){return w>=1000?152:w>=850?125:(w-220)/5;}
static U shortcutStart(void){return w>=1000?164:65;}
static U chipsStart(void){return shortcutStart()+144;}
static U historyLeft(void){return w-201;}
static void navbar(void){
    paint(0,0,w,56,bar);paint(0,55,w,1,border);
    each(i,5){
        U x=12+i*tabWidth();int selected=tabs[i]==channel;U c=selected?bg:bar;
        if(selected){paint(x,0,tabWidth(),55,c);paint(x+8,54,tabWidth()-16,2,accent);}
        glyphIcon(x+14,19,tabs[i],selected?accent:muted);
        typeset(x+42,17,channels[tabs[i]],selected?ink:muted,c,selected?3:7,tabWidth()-42);
    }
    U right=historyLeft();char memory[12];compactCount(memory,historyCount());
    icon(right,19,ICO_MEMORY,muted);
    typeset(right+24,17,"Learning history",0xc3c5d7,bar,4,115);
    roundRect(w-61,17,46,23,7,card);centre(w-61,17,46,memory,0xc8cade,6);
    if(right>=12+tabWidth()*5+183){
        roundRect(right-179,12,159,32,9,card);liveDot(right-166,24,e4bReady?0x84e2b5:accent);
        typeset(right-147,17,e4bReady?"Gemma 4 E4B":"Gemma offline",muted,card,7,124);
    }
}
static void shortcutTitle(char *s,U room,U id){
    Quick *r=disk.shortcuts+id-1;
    if(r->type==8){U n=number(r->arg);copy(s,room,n&&n<=N_PLAN?habits.plan[n-1].versions[0].name:"For you");return;}
    if(!*r->arg){copy(s,room,r->type<=4?tools[r->type]:"Shortcut");return;}
    copy(s,room,r->type==5?"Weather ":r->type==NOTES?"Note ":r->type==TASKS?"Task ":r->type==FOCUS?"Focus ":"");
    add(s,room,r->arg);if(r->type==FOCUS)add(s,room,"m");
}
static U chipWidth(void){return (w-chipsStart()-126)/7;}
static void footer(void){
    U y=h-62;
    paint(0,y,w,62,bar);paint(0,y,w,1,border);
    logo(16,y+13,2);if(w>=1000)bold(65,y+20,"Kite OS",ink,bar,95);
    U start=shortcutStart();
    glyphIcon(start,y+22,7,picker?accent:muted);typeset(start+25,y+20,"Shortcuts",picker?accent:0xe3e3ef,bar,7,116);
    char tm[52]="";if(!mounted)set(tm,badDisk?"Disk error":"RAM only");else set(tm,clockstr);
    typeset(w-116,y+20,tm,0xe3e3ef,bar,4,111);
    nshown=7;
    each(i,7)shown[i]=disk.places[i];
    U cw=chipWidth(),x=chipsStart();

    each(i,nshown){
        U id=shown[i],j=i;
        if(!id){x+=cw;continue;}
        char t[1100]="";shortcutTitle(t,sizeof t,id);
        Quick *item=&disk.shortcuts[id-1];
        outline(x,y+8,cw-5,46,11,disk.protect[j]?blend(accent,bar,74):border,card);
        if(disk.protect[j])roundRect(x+10,y+8,cw-25,2,1,accent);
        if(item->type==FOCUS){
            U mins=number(item->arg);if(!mins)mins=disk.prefs[P_MIN];
            U until=focusUntil(mins);
            char labelTime[30]="";numcat(labelTime,mins);cat(labelTime," min");
            if(until>currentTime){
                U sec=until-currentTime;cat(labelTime,"  ");numcat(labelTime,sec/60);cat(labelTime,":");if(sec%60<10)cat(labelTime,"0");numcat(labelTime,sec%60);
            }
            typeset(x+6,y+10,until>currentTime?"Running":"Focus",until>currentTime?0x84e2b5:accent,card,4,cw-11);
            typeset(x+6,y+30,labelTime,ink,card,4,cw-10);
        }else if(item->type==5){
            char place[128],time[80]="";const char *a=item->arg,*at=find(a," at "),*on=find(a," on "),*last=a+len(a);
            if(at&&at<last)last=at;if(on&&on<last)last=on;
            write_n(place,sizeof place,a,last-a);if(place[0]>='a'&&place[0]<='z')place[0]-=32;
            if(at){U hour=number(at+4);if(find(at,"pm")&&hour<12)hour+=12;if(find(at,"am")&&hour==12)hour=0;
                if(hour<10)cat(time,"0");numcat(time,hour);cat(time,":00 ");}
            each(d,7)if(token(a,week[d])){char day[4];set(day,week[d]);cat(time,day);}
            typeset(x+4,y+10,place,ink,card,4,cw-11);
            typeset(x+5,y+30,*time?time:"Weather",accent,card,4,cw-12);
        }else{
            const char *title=item->type<=CALC?tools[item->type]:item->type==7?"Reader":item->type==8?"For you":"Shortcut";
            typeset(x+7,y+10,title,accent,card,4,cw-17);
            typeset(x+7,y+30,item->type==8?t:*item->arg?item->arg:t,ink,card,4,cw-17);
        }
        x+=cw;
    }
}
static int chatStopping(void){return channel==HOME&&thinking;}
static U composerX(void){return chatStopping()&&left<86?left-(86-left):left;}
static U composerSendX(void){return composerX()+width-46;}
static U composerStopX(void){return composerSendX()+44;}
static void composer(void){
    U y=compose,x=composerX(),send=composerSendX(),dx=width+(chatStopping()?82:0);
    paint(x-1,y-1,dx+2,58,bg);
    frameBox(x,y,dx,56,0x404250,card);
    icon(x+14,y+19,ICO_RIGHT,accent);
    U cursor,start=fieldOffset(draft,pos,width-112,6,&cursor);
    if(*draft)typeset(x+42,y+17,draft+start,ink,card,6,width-101);
    else typeset(x+42,y+17,channel==SETTINGS?"Ask Gemma to change a setting":channel==FILES?"Ask about a file":
          "Ask Gemma anything",soft,card,6,width-101);
    paint(x+40+cursor,y+18,1,20,accent);
    roundRect(send,y+10,36,36,10,accent);icon(send+9,y+19,ICO_SEND,bar);
    if(chatStopping())pill(composerStopX(),y+10,74,"Stop",0);
}
static U introY(void){return 73+(compose-73-305)/2;}
static void welcome(void){
    U x=(w-630)/2,y=introY();
    logo(x+4,y,4);
    U titleEnd=typeset(x+107,y,"Hello.",ink,bg,2,390);
    roundRect(titleEnd+9,y+2,14,33,1,accent);
    txt(x+107,y+53,e4bReady?"Gemma 4 E4B is ready. What would you like to do?":"Gemma is offline. Your tools and memories are available.",0xbbbdd1,bg);
    if(!disk.prefs[P_TIPS])return;
    static const char *const opts[]={"Show my learning history","Help me focus for 15 minutes","Show me what Kite controls"};
    each(i,3){
        U cy=y+117+62*i;
        outline(x,cy,630,51,12,0x2a2c37,0x1b1d28);
        icon(x+20,cy+16,i==0?ICO_MEMORY:i==1?ICO_TIME:ICO_TERMINAL,i==0?accent:i==1?0xb5b4fc:0x8bd8c5);
        typeset(x+62,cy+14,opts[i],0xe2e2ec,card,7,519);
        icon(x+592,cy+16,ICO_GO,soft);
    }
}
static U wrap(U x,U y,U cols,U maxRows,const char *s,U color,U paper,U size,U omit){
    U n=0,drawn=0;char row[512];
    if(cols>508)cols=508;
    while(*s&&drawn<maxRows&&cols){
        U j=0,space=0;
        while(s[j]&&s[j]!='\n'&&j<cols){if(s[j]==' ')space=j;j++;}
        if(j==cols&&space&&s[j]&&s[j]!='\n')j=space;
        while(j&&((Byte)s[j]&192)==128)j--;
        if(!j&&*s!='\n')j=1;
        if(n++>=omit){write_n(row,sizeof row,s,j);label(x,y+drawn*24*size,row,color,paper,size,cols);drawn++;}
        s+=j;if(*s=='\n'||*s==' ')s++;
    }
    return drawn;
}
static U toolButtons;
static int isToolTurn(Turn *r){return eq(r->kind,"Tool preview")||eq(r->kind,"Tool ready");}
static int actionableTool(Turn *r){
    return !scroll&&!thinking&&!*proposal&&(eq(r->kind,"Tool ready")||(eq(r->kind,"Tool preview")&&previewBuilt));
}
static void conversation(void){
    toolButtons=0;
    typeset(left,80,disk.user.title[disk.user.roomIndex],soft,bg,1,width-518);
    pill(left+width-505,72,115,"Actions",0);
    char yours[28]="For you";if(planCount()){cat(yours,"   ");numcat(yours,planCount());}
    pill(left+width-380,72,131,yours,noticePlan!=0);
    pill(left+width-240,72,112,"Chats",0);pill(left+width-116,72,116,"+ New chat",0);
    if(chatPicker){
        each(j,disk.user.roomCount){
            U y=145+j*55;box(left,y,width,47,card);
            char number[12]="";numcat(number,j+1);
            txt(left+20,y+13,number,soft,card);
            bold(left+55,y+13,disk.user.title[j],j==chatChoice?accent:ink,card,width-136);
            if(j==disk.user.roomIndex)txt(left+width-76,y+13,"Active",accent,card);
        }
        return;
    }
    Thread *t=thread();if(!t||!t->count){welcome();return;}
    if(scroll>=t->count)scroll=t->count-1;
    U end=t->count-scroll,room=compose-156,size=disk.prefs[P_SIZE]==1?2:1;
    U cols=(width-108)/(10*size);
    U begin=end,cost=0;
    while(begin){
        Turn *r=t->turns+begin-1;
        U rows=0;const char *a=r->a;
        do{rows++;U j=0;while(*a&&*a!='\n'&&j++<cols-5)a++;if(*a=='\n')a++;}while(*a);
        U need=(*r->q?80:46)+rows*24*size+(begin==end&&actionableTool(r)?52:0);
        if(begin!=end&&cost+need>room)break;
        cost+=need;begin--;
    }
    U y=122;
    for(U i=begin;i<end&&y+62<compose-36;i++){
        Turn *r=t->turns+i;
        if(*r->q){
            typeset(left+4,y,"You",muted,bg,7,86);
            char description[440];const char *question=r->q;
            if(!disk.ui.commands&&*question=='/'){
                if(prefix(question,"/do "))question=skip(question+4);
                if(*question=='/'){actionDescription(description,sizeof description,question);question=description;}
            }
            typeset(left+108,y,question,0xf9c5a6,bg,6,width-111);y+=34;
        }
        typeset(left+4,y,isToolTurn(r)||prefix(r->kind,"E4B")?"Gemma":eq(r->kind,"Learned")||eq(r->kind,"Corrected")?"Memory":eq(r->kind,"Review")?"Review":"System",accent,bg,3,102);
        int buttons=i+1==end&&actionableTool(r);
        U reserve=buttons?96:42;
        U max=compose>y+reserve?(compose-y-reserve)/(24*size):0;
        U used=wrap(left+108,y,cols,max,r->a,ink,bg,size,i==end-1?scrollFile:0);
        y+=used*24*size;
        if(buttons&&y+50<=compose-40){
            toolButtons=y+12;
            if(eq(r->kind,"Tool ready"))pill(left+108,toolButtons,154,"View tools",1);
            else{
                pill(left+108,toolButtons,146,"Save tool",1);
                pill(left+264,toolButtons,115,"Dismiss",0);
                if(suggestCommands)pill(left+389,toolButtons,194,"Command input",0);
            }
            y+=48;
        }
        y+=27;
        if(i+1<end)paint(left,y-14,width,1,border);
    }
}
static void settingsSwitch(U x,U y,int on){
    roundRect(x,y,32,18,9,on?accent:0x414453);
    roundRect(x+(on?16:2),y+2,14,14,7,on?bar:ink);
}
static U wirelessX(void){return left+width-(commandSettingVisible()?371:146);}
static void settingsPage(void){
    U step=(compose-195)/9;if(step>39)step=39;
    bold(left,73,"Most used",0xe1e2f2,bg,190);
    pill(wirelessX()-135,61,125,"Security",0);
    pill(wirelessX(),61,146,"Check Wi-Fi",0);
    if(commandSettingVisible()){
        U x=left+width-213,on=disk.ui.commands;
        outline(x,61,213,36,10,0x393b4b,0x242635);
        typeset(x+13,68,"Commands",ink,0x242635,7,109);
        typeset(x+128,68,on?"On":"Off",on?accent:muted,0x242635,7,37);
        settingsSwitch(x+169,70,on);
    }
    U group=blend(0xffffff,bg,5);
    outline(left,103,width,3*step,14,border,group);
    outline(left,140+3*step,width,(P_COUNT-3)*step,14,border,group);
    each(j,P_COUNT){
        if(j==3)bold(left,108+3*step,"Other settings",0xe1e2f2,bg,230);
        U y=103+j*step+(j>=3?37:0),i=prefAt(j),paper=j==prefRow?blend(accent,group,20):group;
        U ty=y+(step-22)/2;
        if(j!=0&&j!=3)paint(left+16,y,width-32,1,border);
        if(j==prefRow)roundRect(left+2,y+2,width-4,step-4,11,paper);
        icon(left+10,ty+2,j<3&&disk.fixed[j]?ICO_STAR:ICO_PLUS,j<3&&disk.fixed[j]?accent:soft);
        typeset(left+35,ty,names[i],j==prefRow?accent:ink,paper,3,width/2-48);
        char value[128]="";
        if(i==P_NAME)set(value,*disk.name?disk.name:"Choose name");
        else if(i==P_MIN){numcat(value,disk.prefs[i]);cat(value," minutes");}
        else if(i==P_PIN)set(value,"Open shortcuts");
        else set(value,options[i][disk.prefs[i]]);
        U tx=left+width/2;
        if(i==P_AUTO||i==P_TIPS){
            settingsSwitch(tx+42,ty+2,disk.prefs[i]!=0);
        }else if(i==P_ACCENT){
            roundRect(tx+66,ty+2,18,18,9,accent);
            icon(tx+66,ty+2,ICO_CHECK,bar);
        }else if(i!=P_PIN){
            outline(tx-9,ty-1,i==P_MIN?110:i==P_NAME?195:135,25,7,0x404150,0x242633);
        }
        typeset(tx,ty,value,0xe8e8f2,paper,7,i==P_NAME?172:width/2-52);
        if(j==prefRow){
            icon(left+width-48,ty+2,ICO_BACK,accent);
            icon(left+width-28,ty+2,ICO_FORWARD,accent);
        }
    }
    if(*settingsReply){
        U top=compose>540?compose-212:compose-167;
        outline(left,top,width,compose-top-45,14,0x404252,card);
        txt(left+16,top+8,"Gemma 4 E4B     Click to dismiss",accent,card);
        wrap(left+16,top+38,(width-36)/10,(compose-top-85)/24,settingsReply,ink,card,1,scrollFile);
    }else if(!*hint)fine(left,compose-37,"Select + to favourite a setting. Click its value to change it.",soft,bg,width);
}
#include "library.inc"
static void shortcutsPage(void){
    bold(left,84,"Shortcuts",ink,bg,200);
    pill(left+width-113,75,113,"Close",0);
    typeset(left,118,"Choose a shortcut to open it. Click the first column to keep it in a favourite spot.",muted,bg,7,width);
    if(!nOrder)txt(left,190,"Try a calculation or ask for a focus timer to create a shortcut.",ink,bg);
    U rows=(compose-204)/34,start=chosen>=rows?chosen-rows+1:0;
    for(U i=start;i<nOrder&&i<start+rows;i++){
        U id=order[i],y=173+34*(i-start),paper=chosen==i?card:bg;
        int slot=position(id);
        char t[1100]="",z[32]="";
        shortcutTitle(t,sizeof t,id);
        if(i==chosen)outline(left,y,width,33,10,0x393b4a,card);
        else if(i>start)paint(left+12,y,width-24,1,border);
        if(slot>=0){
            if(disk.protect[slot])icon(left+8,y+7,ICO_STAR,accent);
            numcat(z,slot+1);fine(left+30,y+5,z,accent,paper,24);
        }else icon(left+15,y+7,ICO_PLUS,muted);
        icon(left+51,y+7,toolMark(disk.shortcuts[id-1].type),accent);
        typeset(left+78,y+5,t,ink,paper,7,width-210);
        set(z,"");numcat(z,disk.shortcuts[id-1].count);cat(z," uses");
        fine(left+width-125,y+5,z,muted,paper,120);
    }
}
#include "webview.inc"
#include "popup.inc"
#include "dialogview.inc"
static void drawDesktop(void){
    startRaster(io.fb,io.width,io.height,io.pitch,io.bgr);
    w=io.width/density;h=io.height/density;width=w>1220?1030:w-90;left=(w-width)/2;compose=h-143;
    static const U backgrounds[]={0x131521,0x0c1020,0x1b1c22},accents[]={0xffab80,0x83e2c5,0xc4adff,0x8dc9ff};
    bg=backgrounds[disk.prefs[P_WALL]];accent=accents[disk.prefs[P_ACCENT]];
    if(channel==FILES&&!disk.usage[P_ACCENT])accent=accents[2];
    if(!redraw&&editOnly&&channel!=FILES&&!popup&&!form.type&&channel!=WEB&&channel!=MAIL){composer();editOnly=0;return;}
    int overlay=popup&&!picker;
    navbar();footer();
    dimBehind=overlay||form.type;
    paint(0,56,w,h-118,bg);
    if(picker)shortcutsPage();
    else if(channel==SETTINGS)settingsPage();
    else if(channel==FILES)filesPage();
    else if(channel==HOME)conversation();
    else if(channel==WEB||channel==MAIL)webView();
    if((channel==WEB||channel==MAIL||channel==FILES)&&!picker){
        dimBehind=0;if(overlay)popupView();redraw=editOnly=0;return;
    }
    if(!picker)composer();
    if(*proposal&&channel==HOME&&!picker){
        paint(left,compose-42,width,41,bg);
        if(suggestCommands)pill(left,compose-40,200,"Gemma's suggestion",0);
        else fine(left,compose-35,"Review before applying",muted,bg,width-285);
        pill(left+width-274,compose-40,109,"Cancel",0);
        pill(left+width-154,compose-40,154,"Apply",1);
    }else if(suggestCommands&&!previewBuilt&&channel==HOME&&!picker&&!thinking){
        pill(left+width-320,compose-40,115,"No thanks",0);pill(left+width-195,compose-40,195,"Enable commands",1);
    }else if(!previewBuilt&&(*hint||thinking||running||(temporary&&channel==HOME&&!picker)||countTimers(currentTime))){
        char note[1200]="";
        if(*hint)set(note,hint);
        else if(thinking)set(note,progressNote);
        else if(running)set(note,running==3?(fox&&!fox->target?"Connecting to the network...":"Firefox is open in Browser"):"Linux " KITE_ARCH_NAME " VM     F8 to stop");
        else if(temporary&&channel==HOME&&!picker){set(note,"Recent    ");shortcutTitle(note+len(note),sizeof note-len(note),temporary);cat(note,"     Choose Shortcuts to favourite");}
        else{numcat(note,countTimers(currentTime));cat(note," active focus timer(s)");}
        paint(left,compose-39,width,33,bg);label(left,compose-34,note,accent,bg,1,width/10);
        if(thinking&&!picker&&!chatStopping())pill(left+width-110,compose-40,110,"Stop",0);
    }else if(disk.ui.commands&&channel==HOME&&!picker&&disk.threads[0].count)txt(left,compose-34,"Command input on     /help",soft,bg);
    dimBehind=0;
    if(overlay)popupView();
    redraw=editOnly=0;
}

#include "../security/review_view.inc"
static void draw(void){
    drawDesktop();dimBehind=0;
    if(form.type)formView();
    if(pendingReview.kind)reviewView();
}
