// Larger temporary windows use the same proportional text and keyboard
// controls as the browser, with independently scrollable columns.
static U paneX,visibleRows;
static void readerReply(void){
    trim(readerInput);if(!*readerInput)return;
    if(thinking||webWait){set(windowStatus,"Wait for the previous answer to finish.");return;}
    Document *d=fileById(readerId);if(!d)return;
    observeText(H_READER,readerInput,0);
    U previous=attachment;attachment=d->id;
    if(e4bReady){post(readerInput,"Reading the local document...","LLM:E4B");startReply(HOME,readerInput);}
    else{read_file(readerInput,1);save_turn(thread(),readerInput);disk.generation++;}
    readerTurn=thread()->count;readerScroll=0;readerAsk=1;
    attachment=previous;*readerInput=*windowStatus=0;redraw=1;
}
static void readerPanel(void){
    U x=px+23,y=py+77,end=px+pw,bottom=py+ph,tx=paneX+16,room=end-tx-16;
    fine(x,y,"DOCUMENT",accent,card,140);
    smallWrap(x,y+34,paneX-x-23,(ph-187)/21,readerBody(),ink,card,windowLine,0);
    pill(x,bottom-57,146,*windowURL?"Open link":"Open in Files",0);
    fine(x+160,bottom-50,disk.ui.commands?"Arrows scroll":"",muted,card,paneX-x-165);
    logo(tx,y+1,1);bold(tx+28,y,"Gemma",ink,bar,86);
    fine(tx+110,y,"About this text",muted,bar,room-110);
    paint(tx,y+33,room,1,border);y+=49;
    if(readerTurn&&readerTurn<=disk.threads[HOME].count){
        Turn *t=&disk.threads[HOME].turns[readerTurn-1];
        y+=21*smallWrap(tx,y,room,3,t->q,0xf9c5a6,bar,0,0)+14;
        if(bottom>y+115)smallWrap(tx,y,room,(bottom-y-94)/21,t->a,ink,bar,readerScroll,0);
    }else smallWrap(tx,y,room,4,"Ask about this document. The answer will appear here.",muted,bar,0,0);
    fine(tx,bottom-92,*windowStatus?windowStatus:thinking?progressNote:disk.ui.commands?"Page keys scroll the answer":"",muted,bar,room);
    inputLine(tx,bottom-63,room-48,readerInput,len(readerInput),"Ask about the text",readerAsk);
    pill(end-58,bottom-59,42,"^",1);
}
static const char *stepAction(U type){
    if(type==NOTES||type==TASKS)return "Add";
    if(type==P_FORM||type==CALC)return "Calculate";
    if(type==P_TABLE)return "Save row";
    if(type==FOCUS)return focusUntil(habits.plan[selectedPlan].versions[0].part[selectedStep].target)>currentTime?"Stop":"Start";
    return "Open";
}
static void componentPanel(void){
    Plan *p=habits.plan+selectedPlan;Revision *r=p->versions;Component *c=r->part+selectedStep;
    U x=px+20,y=py+80,tx=paneX+22,end=px+pw,bottom=py+ph,room=end-tx-22;
    char info[100]="Version ";numcat(info,r->number);
    cat(info,p->manual?"   /   Custom":p->fixed?"   /   Locked":"   /   Adaptive");
    fine(x,y,info,accent,card,paneX-x-12);
    each(i,r->count){
        char label[140];describePart(r->part+i,label,sizeof label);
        U top=y+42+i*48;int on=i==selectedStep;
        if(on)box(x-4,top-6,paneX-x-11,40,0x323347);
        fine(x+9,top+2,label,on?accent:ink,on?0x323347:card,paneX-x-29);
    }
    pill(x,bottom-59,108,"For you",0);
    if(p->depth>1)pill(x+115,bottom-59,100,"Undo",0);
    char title[168];describePart(c,title,sizeof title);bold(tx,y,title,ink,bar,room);y+=44;
    char detail[1200]="";const char *body=detail,*placeholder="";
    if(c->kind==NOTES){body=*disk.notes?disk.notes:"No notes yet.";placeholder="Add a note";}
    if(c->kind==TASKS){
        U done=0;each(i,disk.ntask)done+=!!disk.tasks[i].done;
        numcat(detail,done);cat(detail," of ");numcat(detail,disk.ntask);cat(detail," complete\n\n");
        each(i,disk.ntask){cat(detail,disk.tasks[i].done?"[x]   ":"[ ]   ");cat(detail,disk.tasks[i].title);cat(detail,"\n");}
        placeholder="Add a task";
    }
    if(c->kind==P_DOC||c->kind==P_READER){Document *d=fileById(c->target);body=d?d->content:"This file was removed.";}
    if(c->kind==P_PREF){say("");setting_value(c->target);set(detail,answer);}
    if(c->kind==FOCUS){
        U until=focusUntil(c->target),sec=until>currentTime?until-currentTime:c->target*60;
        numcat(detail,sec/60);cat(detail,":");if(sec%60<10)cat(detail,"0");numcat(detail,sec%60);
        typeset(tx,y,detail,accent,bar,2,room);*detail=0;
    }
    if(c->kind==P_TABLE){
        placeholder="Enter values separated by commas";
        char liveNotes[840]="";U rows=p->manual?0:gatherNotes(c,liveNotes,sizeof liveNotes);
        numcat(detail,p->entries+rows);cat(detail," records");if(rows){cat(detail,"    /    ");numcat(detail,rows);cat(detail," from Notes");}cat(detail,"\n\n");
        for(U i=p->entries;i;i--){cat(detail,p->record[i-1]);cat(detail,"\n");}
        if(rows)cat(detail,liveNotes);
    }
    if(c->kind==P_FORM||c->kind==CALC){
        placeholder=c->kind==P_FORM?"Enter a value for x":"Enter a calculation";
        if(c->kind==P_FORM&&*windowInput){
            char live[180];if(formula(c->spec,windowInput,live,sizeof live)){typeset(tx,y,live,accent,bar,2,room);y+=60;}
        }
        if(*planText&&(c->kind==CALC||!digit(*planText)))set(detail,planText);
        else if(!*windowInput)set(detail,"Change the input to see the result.");
    }
    if(bottom>y+124)smallWrap(tx,y,room,(bottom-y-103)/21,body,ink,bar,windowLine,0);
    if(*placeholder)inputLine(tx,bottom-62,room-125,windowInput,len(windowInput),placeholder,1);
    fine(tx,bottom-94,*windowStatus?windowStatus:disk.ui.commands?"Tab changes section     Page keys scroll":"Select a section on the left.",soft,bar,room);
    pill(end-139,bottom-58,118,stepAction(c->kind),1);
}
// Share drawing and click geometry, including the 800 x 600 layout.
enum { HISTORY_FORGET_W=100,HISTORY_EDIT_X=110,HISTORY_EDIT_W=154 };
static void historyControls(U row,U x,U y){
    pill(x,y,HISTORY_FORGET_W,"Forget",0);
    if(historyQuestion(row))pill(x+HISTORY_EDIT_X,y,HISTORY_EDIT_W,"Learn answer",1);
}
static void learningPanel(void){
    indexLibrary();int history=windowType==HISTORY_WINDOW;
    U count=history?visibleHistory:visiblePlans,at=history?historyCursor:personalRow;
    U x=px+20,y=py+78,tx=paneX+20,end=px+pw,bottom=py+ph,room=end-tx-22;
    pill(x,y-6,103,"For you",!history);pill(x+110,y-6,105,"History",history);
    visibleRows=(ph-199)/40;
    if(at<personalFirst)personalFirst=at;
    if(at>=personalFirst+visibleRows)personalFirst=at-visibleRows+1;
    for(U i=personalFirst;i<count&&i<personalFirst+visibleRows;i++){
        char line[160]="";U top=y+52+(i-personalFirst)*40;
        if(history&&historyIndex[i]>=MAX_HISTORY){
            Lesson *m=lessonAt(historyIndex[i]-MAX_HISTORY);
            set(line,"Memory    ");cat(line,m->q);
        }else if(history){Observation *o=observation(historyIndex[i]);numcat(line,o->number);cat(line,"    ");cat(line,historySource[o->source]);cat(line,"   ");cat(line,o->body);}
        else{U n=planIndex[i];numcat(line,n+1);cat(line,"    ");cat(line,habits.plan[n].versions[0].name);}
        if(i==at)box(x-4,top-5,paneX-x-10,34,0x323347);
        fine(x+6,top,line,i==at?accent:ink,i==at?0x323347:card,paneX-x-22);
    }
    if(!count)fine(x,y+54,history?"No matching entries":"Your tools will appear here",muted,card,paneX-x-10);
    pill(x,bottom-59,211,habits.paused?"Resume learning":"Pause learning",0);
    if(history){
        inputLine(tx,y-8,room-140,historySearch,len(historySearch),"Search learning history",1);
        pill(end-150,y-4,128,"Clear activity",0);
        char tally[96]="";numcat(tally,historyCount());cat(tally,historyCount()==1?" entry":" entries");
        fine(end-393,py+17,tally,muted,card,130);
        if(count&&historyIndex[at]>=MAX_HISTORY){
            Lesson *m=lessonAt(historyIndex[at]-MAX_HISTORY);
            fine(tx,y+52,"Saved answer",accent,bar,room);
            char body[KTEXT*2+64]="";cat(body,m->q);cat(body,"\n\n");
            if(m->tool){cat(body,"Open ");cat(body,tools[m->tool]);}else cat(body,m->a);
            smallWrap(tx,y+88,room,(ph-245)/21,body,ink,bar,windowLine,0);
            historyControls(historyIndex[at],tx,bottom-59);
        }else if(count){
            Observation *o=observation(historyIndex[at]);char text[120]="",d[30];displayDate(o->day,d,sizeof d);
            set(text,historySource[o->source]);cat(text,"    ");cat(text,d);cat(text,"    Uses  ");numcat(text,o->count);
            if(o->edits){cat(text,"    Edits  ");numcat(text,o->edits);}
            fine(tx,y+52,text,accent,bar,room);
            smallWrap(tx,y+93,room,(ph-257)/21,o->body,ink,bar,windowLine,0);
            historyControls(historyIndex[at],tx,bottom-59);
        }
    }else if(count){
        Plan *p=habits.plan+planIndex[at];Revision *r=p->versions;
        typeset(tx,y,r->name,ink,bar,5,room);
        char text[540]="Version ";numcat(text,r->number);cat(text,"     Opened ");numcat(text,p->opened);cat(text," times\n");
        if(!p->manual){cat(text,"Based on ");numcat(text,r->evidence);cat(text," repeated uses.\n");}
        cat(text,"\n");
        each(i,r->count){char s[130];describePart(r->part+i,s,sizeof s);numcat(text,i+1);cat(text,"    ");cat(text,s);cat(text,"\n");}
        smallWrap(tx,y+62,room,(ph-217)/21,text,muted,bar,0,0);
        pill(tx,bottom-59,99,"Open",1);
        if(!p->manual)pill(tx+108,bottom-59,102,p->fixed?"Unlock":"Lock",0);
        if(p->depth>1)pill(tx+218,bottom-59,90,"Undo",0);
    }else{
        typeset(tx,y,"Built around you",ink,bar,5,room);
        smallWrap(tx,y+65,room,(ph-224)/21,"Gemma learns from questions and actions across Kite. Repeated activities can become personal tools.\n\nTry 12*1.1, 20*1.1 and 35*1.1. Kite can turn the changing number into an input field.\n\nChoose Actions in Terminal to ask Gemma for a personalised design.",muted,bar,0,0);
        pill(tx,bottom-59,166,"Design a tool",1);
    }
}
static void panelView(void){
    pw=w>1150?1040:w-58;ph=h>760?534:h-180;if(ph<382)ph=382;
    px=(w-pw)/2;py=(h-ph)/2;U end=px+pw;
    paneX=px+(windowType==READING_WINDOW?pw*57/100:pw*38/100);
    dialogFrame(px,py,pw,ph);
    // Stop the divided pane at the inner arc of the original sheet.
    roundRect(paneX,py+58,end-paneX-1,ph-59,20,bar);
    paint(paneX,py+58,end-paneX-1,21,bar);paint(paneX,py+58,22,ph-59,bar);
    paint(paneX,py+58,1,ph-59,border);
    logo(px+20,py+20,1);bold(px+49,py+17,popLabel,ink,card,pw-275);
    int i=position(windowKey);
    if(windowKey)pill(end-203,py+10,134,i>=0&&disk.protect[i]?"* Favourited":"+ Favourite",windowPin);
    else fine(end-258,py+17,habits.paused?"Learning paused":"Learning locally",0x99dfc4,card,172);
    pill(end-55,py+10,38,"x",0);
    if(windowType==READING_WINDOW)readerPanel();
    else if(windowType==TOOL_WINDOW)componentPanel();
    else learningPanel();
    if(windowPin){
        box(px+12,py+ph-81,pw-24,74,bar);
        each(j,7){char t[]="1";t[0]+=j;pill(px+24+j*55,py+ph-62,48,t,(int)j==i);}
        pill(end-165,py+ph-62,136,"Release",0);
    }
}
static void panelSelect(void){
    if(visiblePlans)openPlan(planIndex[personalRow]);
    else{closePopup();designDialog();}
}
static void panelKey(int k){
    redraw=1;
    if(windowType==READING_WINDOW){
        if(k==UP||k==DOWN){windowLine=k==UP?(windowLine>2?windowLine-3:0):windowLine+3;return;}
        if(k==PGUP||k==PGDN){readerScroll=k==PGUP?(readerScroll>2?readerScroll-3:0):readerScroll+3;return;}
        if(k==9){readerAsk=!readerAsk;return;}
        if(k==13){if(readerAsk||*readerInput)readerReply();else windowSubmit();return;}
        readerAsk=1;editField(k,readerInput,sizeof readerInput);return;
    }
    if(k==PGUP||k==PGDN){windowLine=k==PGUP?(windowLine>2?windowLine-3:0):windowLine+3;return;}
    if(windowType==TOOL_WINDOW){
        U n=habits.plan[selectedPlan].versions[0].count;
        if(k==9||k==DOWN||k==UP)chooseComponent((selectedStep+(k==UP?n-1:1))%n);
        else if(k==13)runComponent();
        else if(k==2)showLibrary(0);
        else{editField(k,windowInput,sizeof windowInput);*planText=0;}
        return;
    }
    int history=windowType==HISTORY_WINDOW;
    indexLibrary();U count=history?visibleHistory:visiblePlans;
    U *at=history?&historyCursor:&personalRow;
    if(k==9){showLibrary(!history);return;}
    if(count&&(k==UP||k==DOWN)){*at=(*at+(k==UP?count-1:1))%count;windowLine=0;return;}
    if(history){
        if(k==DELETEKEY&&count){forgetHistoryRow(historyIndex[*at]);return;}
        editField(k,historySearch,sizeof historySearch);historyCursor=personalFirst=windowLine=0;
    }else if(k==13)panelSelect();
}
static void panelClick(U x,U y){
    U end=px+pw,bottom=py+ph,tx=paneX+20;
    if(windowPin){
        if(y>=bottom-65){
            if(x>=px+24&&x<px+409)windowStar((x-px-24)/55+1);
            else if(x>=end-165)windowStar(0);
        }
        return;
    }
    if(windowType==READING_WINDOW){
        readerAsk=x>=paneX;
        if(y>=bottom-63&&x>=end-60)readerReply();
        else if(y>=bottom-61&&x>=px+23&&x<px+169)windowSubmit();
        return;
    }
    if(windowType==TOOL_WINDOW){
        Plan *p=habits.plan+selectedPlan;
        if(y>=bottom-64){
            if(x<px+130)showLibrary(0);
            else if(x<px+235&&p->depth>1){undoPlan(selectedPlan);chooseComponent(0);}
            else if(x>=end-140)runComponent();
        }else if(x<paneX&&y>=py+116&&(y-py-116)/48<p->versions[0].count)chooseComponent((y-py-116)/48);
        return;
    }
    int history=windowType==HISTORY_WINDOW;
    indexLibrary();
    if(history&&x>=end-150&&x<end-22&&y>=py+74&&y<py+110){
        startDialog(D_CLEAR_LEARNING,"Learning history","","","Clear and pause");return;
    }
    if(x<paneX){
        if(y>=bottom-64){setLearning(habits.paused);return;}
        if(y<py+110){showLibrary(x>=px+130);return;}
        if(y>=py+125){U row=personalFirst+(y-py-125)/40;
            if(history&&row<visibleHistory)historyCursor=row;
            if(!history&&row<visiblePlans)personalRow=row;
            windowLine=0;
        }
    }else if(y>=bottom-64&&x>=tx){
        if(history&&visibleHistory){
            U row=historyIndex[historyCursor];
            if(y<bottom-59||y>=bottom-23)return;
            if(x<tx+HISTORY_FORGET_W)forgetHistoryRow(row);
            else if(x>=tx+HISTORY_EDIT_X&&x<tx+HISTORY_EDIT_X+HISTORY_EDIT_W)beginHistoryEdit(row);
        }else if(!history){
            if(!visiblePlans||x<tx+100)panelSelect();
            else if(x<tx+212){Plan *p=habits.plan+planIndex[personalRow];if(!p->manual){p->fixed=!p->fixed;disk.generation++;}}
            else if(x<tx+309)undoPlan(planIndex[personalRow]);
        }
    }
}
