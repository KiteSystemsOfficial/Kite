static U webDragging,wx,wy,ww,wh,splitWeb,barStart,barWidth;

// A matching viewport copies the exact Firefox pixels at both display
// densities. Only legacy and oversized displays need the resampler.
typedef struct { U index,weight; } SamplePoint;
static SamplePoint sampleAt(U i,U from,U to){
    U n=(2*i+1)*from*128/to;
    U v=n>128?n-128:0;
    if(v>=(from-1)*256)return (SamplePoint){from-2,256};
    return (SamplePoint){v>>8,v&255};
}
static inline U filterPair(U a,U b,U t){
    U rb=(a&0xff00ff)*(256-t)+(b&0xff00ff)*t+0x800080;
    U g=(a&0xff00)*(256-t)+(b&0xff00)*t+0x8000;
    return ((rb>>8)&0xff00ff)|((g>>8)&0xff00);
}
static void drawGuestSurface(U page){
    static SamplePoint col[4096];
    static U scan[2][4096];
    U cached[2]={~0u,~0u};
    U dx=ww*density,dy=wh*density;
    if(io.bgr&&(N)surfaceW*surfaceH<=FOX_CAPACITY&&
       renderRectangle(wx*density,wy*density,dx,dy,0,fox->pixels[page],surfaceW,surfaceH))return;
    if(dx==surfaceW&&dy==surfaceH&&wx*density+dx<=io.width&&wy*density+dy<=io.height){
        const volatile U *src=fox->pixels[page];
        each(j,dy){
            U *dst=io.fb+(j+wy*density)*io.pitch+wx*density;
            if(io.bgr){each(i,dx)dst[i]=src[i]&0xffffff;}
            else{each(i,dx)dst[i]=nativePixel(src[i]);}
            src+=dx;
        }
        return;
    }
    if(!dx||!dy||dx>4096||wx*density+dx>io.width||wy*density+dy>io.height)return;
    each(i,dx)col[i]=sampleAt(i,surfaceW,dx);
    each(j,dy){
        SamplePoint y=sampleAt(j,surfaceH,dy);
        for(U k=y.index;k<=y.index+1;k++){
            if(cached[k&1]==k)continue;
            const volatile U *src=fox->pixels[page]+k*surfaceW;
            U *line=scan[k&1];
            each(i,dx){U a=col[i].index;line[i]=filterPair(src[a],src[a+1],col[i].weight);}
            cached[k&1]=k;
        }
        U *a=scan[y.index&1],*b=scan[(y.index+1)&1];
        U *dst=io.fb+(j+wy*density)*io.pitch+wx*density;
        each(i,dx)dst[i]=nativePixel(filterPair(a[i],b[i],y.weight));
    }
}
static void viewSurface(U top,U bottom){
    wx=0;wy=top;ww=splitWeb;wh=bottom-top;
    // The Messages tab shares the guest. Keep its different header height
    // from stretching WhatsApp while Browser uses every available pixel.
    if(channel==MAIL){
        wh=ww*surfaceH/surfaceW;
        if(wh>bottom-top){wh=bottom-top;ww=wh*surfaceW/surfaceH;}
        wx=(splitWeb-ww)/2;wy=top+(bottom-top-wh)/2;
    }
    if(fox){
        foxLastFrame=__atomic_load_n(&fox->paint,__ATOMIC_ACQUIRE);foxLastState=fox->state;foxLastReader=fox->reader;
        displayTab=fox->readySlot==activeSite?fox->visible:3;
    }else displayTab=0;
    if(fox&&foxLastFrame&&displayTab==(channel==MAIL?2:1)){
        drawGuestSurface(fox->page&1);
    }else{
        U x=wx+30,y=(top+bottom)/2-78;
        logo(x,y,3);label(x+74,y,channel==MAIL?"Messages":"Firefox",ink,bg,2,14);
        const char *state=fox?(foxLastState<1?"Starting the network session...":foxLastState==1?"Connecting the display...":channel==MAIL?"Opening WhatsApp Web...":"Connecting to Firefox..."):foxError;
        wrap(x,y+74,(ww-66)/10,3,state,muted,bg,1,0);
        if(fox&&channel==WEB)label(x,y+134,"Ask a question in the box above.",accent,bg,1,(ww-66)/10);
    }
}
static const char *nextQuestion(void){
    // The display refreshes far more often than learning history changes.
    static U generation,entries,paused,ready;
    static char prompt[96];
    if(*suggested)return suggested;
    if(!ready||generation!=journal.serial||entries!=journal.count||paused!=habits.paused){
        set(prompt,usualPageQuestion());generation=journal.serial;entries=journal.count;paused=habits.paused;ready=1;
    }
    return prompt;
}
static void webView(void){
    int mail=channel==MAIL;
    splitWeb=browserSplit(w);
    U end=h-62,tx=splitWeb+16,tw=w-tx-16,cols=tw/10;
    barWidth=splitWeb>825?splitWeb-300:splitWeb-204;
    barStart=(splitWeb-barWidth)/2;
    paint(splitWeb,56,w-splitWeb,end-56,bar);paint(splitWeb,56,1,end-56,border);
    if(!mail){
        pill(11,76,36,"<",0);pill(53,76,36,">",0);
        if(barStart>130)pill(95,76,36,"R",0);
        inputLine(barStart,72,barWidth-55,browserBar,browserCaret,barWidth>365?"Ask a question to search the web":"Search the web",webFocus==1);
        pill(barStart+barWidth-50,76,50,"Go",1);
        pill(barStart+barWidth+12,76,barStart-24,"Home",0);
        paint(0,131,splitWeb,1,border);
        if(*recommendation&&*browserBar&&webFocus==1){
            typeset(16,138,"Suggested",accent,bg,1,100);typeset(118,138,recommendation,ink,bg,1,splitWeb-128);
        }else typeset(16,138,*currentLink?currentLink:"Firefox on Kite",soft,bg,1,splitWeb-25);
    }else{
        bold(24,75,"WhatsApp Web",ink,bg,180);typeset(191,75,"Messages stay separate from Terminal",muted,bg,1,splitWeb-205);
    }
    viewSurface(mail?111:PAGE_TOP,end);
    logo(tx,73,1);bold(tx+35,74,"Gemma",ink,bar,95);
    if(tw>300)fine(tx+104,74,mail?"Active chat":"About this page",muted,bar,tw-190);
    pill(w-100,66,84,"Learn",0);
    paint(tx,110,tw,1,border);
    U y=127,stop=end-(mail?185:143);
    if(webThread.count){
        if(webHistory>=webThread.count)webHistory=0;
        U i=webThread.count-1-webHistory;Turn *last=&webThread.turns[i];
        y+=wrap(tx,y,cols,2,last->q,ink,bar,1,0)*24+9;
        if(!mail&&*webLinks[i]){
            typeset(tx,y,webLinks[i],accent,bar,1,tw);y+=29;
        }
        if(stop>y+21)wrap(tx,y,cols,(stop-y)/24,last->a,muted,bar,1,webOffset);
    }else{
        y+=wrap(tx,y,cols,3,mail?"What would help with this conversation?":"What can I do on this page?",ink,bar,1,0)*24+12;
        wrap(tx,y,cols,5,mail?"Open a chat, then request a summary or a reply. Review drafts in WhatsApp before sending.":"Ask me to explain a passage, switch tabs or save a copy of this page.",muted,bar,1,0);
    }
    const char *state=*webIssue?webIssue:thinking?progressNote:webWait?"Reading the page...":!fox?"Select the tab to reopen":!fox->reader?"Connecting...":mail?"Only the active chat is read":"";
    typeset(tx,end-(mail?176:135),state,accent,bar,1,tw);
    if(mail){
        pill(tx,end-144,tw/2-4,"Summary",0);pill(tx+tw/2+4,end-144,tw/2-4,"Draft reply",0);
        pill(tx,end-100,tw/2-4,autoDraft?"Auto draft on":"Auto draft",autoDraft);
        pill(tx+tw/2+4,end-100,tw/2-4,"Insert draft",0);
    }else{
        if(thinking||webWait)pill(tx,end-100,tw,"Stop",0);
        else if(pageProposal&&!webHistory){pill(tx,end-100,tw/2-4,"Cancel",0);pill(tx+tw/2+4,end-100,tw/2-4,"Review",1);}
        else{const char *prompt=nextQuestion();pill(tx,end-100,tw,*prompt?prompt:"Summarise this page",0);}
    }
    inputLine(tx,end-55,tw-51,drafts[channel],caret[channel],mail?"Ask about this chat":tw>300?"Ask Gemma about this page":"Ask about this page",webFocus==2);
    pill(w-61,end-51,45,"^",1);
}
static void reviewPageAction(void);
static int webClick(U x,U y){
    U end=h-62;int mail=channel==MAIL;
    if(x>=splitWeb){
        if(y>=66&&y<102&&x>=w-100){rememberExcerpt();return 0;}
        if(y<111)return 0;
        webFocus=2;
        if(y>=end-58){if(x>=w-66)return 13;return 0;}
        int right=x>=(w+splitWeb)/2;
        if(y>=end-100&&y<end-64){
            if(mail){if(right)insertMessage();else{enableDrafts();}}
            else if(thinking||webWait)return F1+8;
            else if(pageProposal&&!webHistory){if(right)reviewPageAction();else clearPageAction();}
            else if(!*drafts[WEB]){
                const char *prompt=nextQuestion();draftText(*prompt?prompt:"Summarise this page");
            }
        }else if(mail&&y>=end-144&&y<end-108){
            sidebarAsk(right?"Draft a short reply to the latest message.":"Summarise the open conversation.");
        }else if(!mail&&webThread.count&&y>145&&y<217){
            U i=webThread.count-1-webHistory;
            if(*webLinks[i]&&!thinking&&!webWait)openReviewedLink(webLinks[i]);
        }
        return 0;
    }
    if(!mail&&y<PAGE_TOP){
        if(y>=131){
            if(*recommendation&&webFocus==1&&*browserBar)draftText(recommendation);
            return 0;
        }
        if(x<barStart){foxEvent(x<50?FOX_BACK:x<92?FOX_FORWARD:FOX_KEY,0x10000+'r',0);*currentLink=0;return 0;}
        webFocus=1;
        if(x>=barStart+barWidth){
            if(webWait)webAnswer("Stopped reading.");
            if(thinking&&originTab==WEB)cancelReply();
            clearPageAction();
            webOrigin=READ_WEB;webAction=webRequest=webFollowing=webAuto=0;
            if(queueBrowserPage("file:///welcome.html")){
                *currentLink=*webTopic=*webPlan=*previousURL=*contextURL=*webExcerpt=*webSource=*suggested=*webIssue=0;
                *browserBar=*recommendation=0;browserCaret=0;
            }else set(webIssue,"Firefox is busy. Try again.");
            return 0;
        }
        if(x>=barStart+barWidth-53)return 13;
        return 0;
    }
    if(fox&&fox->readySlot==activeSite&&displayTab==(mail?2:1)&&x>=wx&&x<wx+ww&&y>=wy&&y<wy+wh){
        U bx=(x-wx)*surfaceW/ww,by=(y-wy)*surfaceH/wh;
        webFocus=0;webDragging=foxEvent(FOX_PRESS,bx,by);
    }
    return 0;
}
static int webKey(int k){
    if(k==12||k==11){webFocus=channel==MAIL?2:1;redraw=1;return 1;}
    if(k==9&&webFocus&&channel==WEB){webFocus=webFocus==1?2:1;redraw=1;return 1;}
    if(!webFocus){
        // Keep Firefox native switches and windows inside the managed tabs.
        if(ctrl&&(k==20||k==23||k==14||k==17||k==16)){
            if(channel==WEB&&k==20)chooseSite((activeSite+1)%FOX_TABS);
            return 1;
        }
        U sym=k;
        if(ctrl&&k>0&&k<=26)sym=0x10000+k+96;
        else switch(k){
            case 8:sym=0xff08;break;case 9:sym=0xff09;break;case 13:sym=0xff0d;break;
            case 27:sym=0xff1b;break;case UP:sym=0xff52;break;case DOWN:sym=0xff54;break;
            case LEFT:sym=0xff51;break;case RIGHT:sym=0xff53;break;case PGUP:sym=0xff55;break;
            case PGDN:sym=0xff56;break;case HOMEKEY:sym=0xff50;break;case ENDKEY:sym=0xff57;break;
            case DELETEKEY:sym=0xffff;break;
        }
        if(fox&&fox->readySlot==activeSite&&fox->visible==(channel==MAIL?2:1))foxEvent(FOX_KEY,sym,0);return 1;
    }
    if(k==PGUP||k==PGDN||k==UP||k==DOWN){
        if(k==UP&&webHistory+1<webThread.count)webHistory++;
        if(k==DOWN&&webHistory)webHistory--;
        if(k==PGUP)webOffset=webOffset>3?webOffset-3:0;
        if(k==PGDN&&webOffset<64)webOffset+=3;
        if(k==UP||k==DOWN)webOffset=0;
        redraw=1;return 1;
    }
    if(k==13){
        char q[KTEXT+1];set(q,skip(draft));trim(q);
        if(*q=='/'&&!disk.ui.commands){
            set(webIssue,channel==WEB?"Ask your question in words.":"Ask about the chat in your own words.");
            redraw=1;return 1;
        }
        if(!webWait&&!thinking){draftText("");rankSearches("");}
        if(*q){if(webFocus==1&&channel==WEB){webAction=0;askBrowser(q,SEARCH_WEB);editCounts[WEB]=0;if(!*webIssue)webFocus=2;}else sidebarAsk(q);}
        return 1;
    }
    return 0;
}
