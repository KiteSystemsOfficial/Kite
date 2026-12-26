static void finishReview(int accept){
    Review r=pendingReview;
    clear(&pendingReview,sizeof pendingReview);reviewMore=reviewScroll=0;redraw=1;
    int current=reviewCurrent(&r);
    if(!current||!accept){
        recordSecurity(r.kind,current?REJECTED:EXPIRED);
        if(r.kind==RV_RESULT){webAnswer("Stopped before opening the result.");clear(pageCopy,sizeof pageCopy);}
        if(r.kind==RV_WEB&&r.parameter&&browserMessages.count)
            set(browserMessages.turns[browserMessages.count-1].a,"Stopped before searching.");
        webAction=0;*actionLink=0;
        set(hint,current?"Cancelled.":"Request expired or changed. Ask again.");
        set(webIssue,hint);clear(&r,sizeof r);return;
    }
    recordSecurity(r.kind,ACCEPTED);
    replaying=&r;
    switch(r.kind){
    case RV_WEB:
        if(!r.parameter||browserMessages.count)
            beginWeb(r.value,SEARCH_WEB,r.parameter?browserMessages.turns+browserMessages.count-1:0);
        break;
    case RV_RESULT:openResult(r.value);break;
    case RV_LINK:openReviewedLink(r.value);break;
    case RV_DOWNLOAD:downloadRequest(r.value,r.other);break;
    case RV_WEATHER:weather(r.value);break;
    case RV_SHARE:readyShare(r.value);break;
    case RV_INSERT:insertMessage();break;
    case RV_AUTO:enableDrafts();break;
    case RV_MESSAGE:requestWeb(r.value,MESSAGE_WEB);break;
    case RV_PAGE:webAction=r.parameter;requestWeb(r.value,READ_WEB);break;
    case RV_LEARN:
        if(!r.parameter)rememberExcerpt();
        else{char q[1040]="/learn ";cat(q,r.value);sidebarAsk(q);}break;
    case RV_FORGET:forgetHistoryRow(r.parameter);break;
    case RV_LOCAL:{char q[KTEXT+1];set(q,skip(draft));trim(q);if(identicalURL(q,r.value))submit();break;}
    case RV_NOTE:sidebarAsk(r.value);break;
    case RV_ERASE:erasePrivateHistory();break;
    }
    replaying=0;clear(&r,sizeof r);
}
static void reviewInput(int k){
    if(k==27||!reviewCurrent(&pendingReview)){finishReview(0);return;}
    int x=mx-(int)(w-640)/2-24,y=my-(int)(h-420)/2;
    int pressed=k==CLICK&&y>=355&&y<391;
    if(pressed&&x>=319&&x<431)finishReview(0);
    else if(pressed&&!reviewMore&&x>=444&&x<590)finishReview(1);
    else if((k==WHEEL_DOWN||(pressed&&x>=96&&x<196))&&reviewMore)reviewScroll+=10;
    else if((k==WHEEL_UP||(pressed&&x>=0&&x<85))&&reviewScroll)reviewScroll-=10;
    redraw=1;
}
