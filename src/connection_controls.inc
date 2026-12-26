// Wi-Fi and Security share one supervisor policy. Pausing an existing
// connection leaves pages in place. An offline browser boot has no adapter.
static int needsFreshBrowser(void){
    return desk->hasNet&&desk->pausedNet&&running&&!desk->browserNet;
}
static const char *toggleInternet(void){
    checkWireless();
    if(!desk->hasNet)return "This session started without a network adapter.";
    if(needsFreshBrowser())return "Use Wi-Fi in Settings to reopen Firefox with internet access.";
    desk->arg=!desk->pausedNet;
    if(!request(D_NETWORK))return "Unable to change internet access right now.";
    connectionResult=CHECK_NONE;
    if(desk->pausedNet&&netTask)netResult("Internet access was turned off.");
    return desk->pausedNet?"Kite is offline. Other devices are unaffected.":"Kite can use the shared connection.";
}
static void showWireless(void){
    checkWireless();startDialog(D_WIRELESS,"Wi-Fi & internet","","","");
}
static void checkInternet(void){
    checkWireless();
    if(!internetAllowed())return;
    if(netTask==NET_PROBE)return;
    if(netTask){set(form.issue,"Wait for the current transfer to finish.");return;}
    if(running&&!desk->browserNet){set(form.issue,"Reopen Firefox to use the network.");return;}
    *form.issue=0;connectionResult=CHECK_NONE;radioResult=KW_IDLE;
    checkingAlone=!running;checkedRoute=routeVersion();
    queueURL("https://detectportal.firefox.com/success.txt",NET_PROBE);
    if(netTask==NET_PROBE)netTimeout=milliseconds()+85000;
}
// The sign-in dialog consumes its own keystrokes, even if a scan expires.
// Back, lock and close all clear the field. An expired selection never moves
// the next key into chat. D_JOIN with menu=0 is the offline Firefox prompt.
static N radioStarted;
static void networkList(void){
    wipeRadioInput();radioSent=radioSelected=0;
    form.menu=0;form.type=D_NETWORKS;set(form.title,"Nearby Wi-Fi");*form.issue=0;
}
static void radioError(U status){
    forgetRadioKey();networkList();form.offset=0;radioResult=status;redraw=1;
}
static int radioFresh(void){
    return radioCount&&radioVersion&&radioAvailable()&&airRead(&air->version)==radioVersion&&
           milliseconds()-radioWhen<90000;
}
static void requestRadio(U action,U row){
    if(radioPending||!internetAllowed())return;
    if(action==KW_SCAN){
        networkList();form.offset=0;
        radioCount=radioVersion=0;clear(radioRows,sizeof radioRows);
    }
    *form.issue=0;
    radioRequestId=issueRadio(action,radioVersion,row);
    if(!radioRequestId){radioError(KW_UNAVAILABLE);return;}
    radioPending=action;radioResult=KW_WORK;radioStarted=milliseconds();
}
static int personalOrOpen(U kind){return kind>=SEC_OPEN&&kind<=SEC_MIXED;}
static void chooseRadio(U row){
    if(row>=radioCount||radioRows[row].current||radioPending)return;
    if(!radioFresh()){radioError(KW_CHANGED);return;}
    if(!personalOrOpen(radioRows[row].security)){radioResult=KW_UNSUPPORTED;return;}
    wipeRadioInput();radioSelected=row;radioSent=0;radioResult=KW_LIST;
    form.type=D_JOIN;form.menu=1;set(form.title,"Join Wi-Fi");*form.issue=0;
}
static void submitWireless(void){
    if(radioPending)return;
    if(!radioFresh()||radioSelected>=radioCount){radioError(KW_CHANGED);return;}
    U mode=radioRows[radioSelected].security;
    if(!personalOrOpen(mode)||radioRows[radioSelected].current){radioError(KW_CHANGED);return;}
    if(mode!=SEC_OPEN&&radioInput.length<8){set(form.issue,"Enter at least 8 characters.");return;}
    requestRadio(KW_JOIN,radioSelected);
}
static void connectionTick(void){
    static N next;static U oldPath,oldResult,oldPort,oldStatus;
    N now=milliseconds();
    if(now<next)return;
    next=now+100;
    U port=radioAvailable(),path=routeKind(),status=lastResult();
    if(path!=oldPath||status!=oldResult||port!=oldPort){
        redraw=1;oldPath=path;oldResult=status;oldPort=port;
    }
    if(!radioPending){
        if(radioCount&&!radioFresh())radioError(port?KW_CHANGED:KW_UNAVAILABLE);
        return;
    }
    if(!port||now-radioStarted>110000||!internetAllowed()){
        radioError(KW_UNAVAILABLE);return;
    }
    U state=airRead(&air->status);
    if(oldStatus!=state){oldStatus=state;redraw=1;}
    if(airRead(&air->reply)!=radioRequestId){
        if(radioPending==KW_JOIN&&state==KW_SEND&&!radioSent&&
           airRead(&air->challenge)==radioRequestId){
            if(!sendRadioInput())radioError(KW_CHANGED);
            redraw=1;
        }
        return;
    }
    U result=airRead(&air->status),pending=radioPending;
    radioPending=0;
    radioResult=result<=KW_REJECTED?result:KW_FAILED;
    if(pending==KW_SCAN&&radioResult==KW_LIST){
        U n=air->count;
        radioVersion=airRead(&air->version);
        if(n>KW_MAX||!radioVersion){radioError(KW_FAILED);return;}
        each(i,n){
            KWEntry r=air->rows[i];
            if(!r.length||r.length>32||r.security>SEC_OWE||r.bars>4||r.current>1){
                radioError(KW_FAILED);return;
            }
            radioRows[i]=r;
        }
        if(airRead(&air->version)!=radioVersion){radioError(KW_CHANGED);return;}
        radioWhen=now;radioCount=n;
    }
    if(pending==KW_JOIN||pending==KW_POWER)connectionResult=CHECK_NONE;
    if(pending==KW_JOIN){
        wipeRadioInput();radioSent=0;
        if(result==KW_CONNECTED){
            forgetRadioKey();form.type=D_WIRELESS;form.menu=0;
            set(form.title,"Wi-Fi & internet");*form.issue=0;radioResult=KW_CONNECTED;
        }else if(result==KW_REJECTED&&radioFresh()){
            set(form.issue,"Couldn’t join. Check the password and try again.");
        }else networkList();
    }
    if(result==KW_CHANGED||result==KW_PERMISSION||result==KW_RADIO_OFF||result==KW_UNAVAILABLE)
        radioError(result);
    if(pending==KW_POWER&&result==KW_POWERED)requestRadio(KW_SCAN,0);
    redraw=1;
}
static void backWireless(void){
    if(form.type==D_WIRELESS){closeDialog();return;}
    if(form.type==D_JOIN&&form.menu&&!radioPending){
        networkList();radioResult=KW_LIST;return;
    }
    showWireless();
}
static void connectionKey(int k){
    if(k==27){backWireless();return;}
    if(radioPending)return;
    if(form.type==D_JOIN&&form.menu){
        if(radioSelected>=radioCount||radioRows[radioSelected].security==SEC_OPEN)return;
        if(k==13){submitWireless();return;}
        if(k==8&&radioInput.length)radioInput.bytes[--radioInput.length]=0;
        if(k>=32&&k<127){
            if(radioInput.length==KW_LIMIT){set(form.issue,"Use up to 63 characters.");return;}
            radioInput.bytes[radioInput.length++]=(Byte)k;
        }
        *form.issue=0;return;
    }
    if(form.type==D_NETWORKS){
        if((k==UP||k==PGUP)&&form.offset>=4)form.offset-=4;
        if((k==DOWN||k==PGDN)&&form.offset+4<radioCount)form.offset+=4;
    }
}
static void connectionClick(U x,U y){
    int bottom=y>=317&&y<353;
    if(form.type==D_JOIN){
        if(bottom&&x>=296&&x<407)backWireless();
        else if(bottom&&x>=420){
            if(form.menu){submitWireless();return;}
            if(!needsFreshBrowser()||netTask||webWait){showWireless();return;}
            service(1);
            const char *msg=toggleInternet();
            if(internetAllowed()){closeDialog();changeTab(WEB);}
            else{showWireless();set(form.issue,msg);}
        }
        return;
    }
    if(form.type==D_NETWORKS){
        if(bottom&&x>=474){showWireless();return;}
        if(radioPending)return;
        if(bottom){
            if(x<104)connectionKey(PGUP);
            else if(x>=114&&x<198)connectionKey(PGDN);
            else if(x>=300&&x<462&&radioAvailable())requestRadio(radioResult==KW_RADIO_OFF?KW_POWER:KW_SCAN,0);
        }else if(y>=94&&y<270&&(y-94)%44<40)chooseRadio(form.offset+(y-94)/44);
        return;
    }
    if(bottom&&x>=478){closeDialog();return;}
    if(desk->hasNet&&x>=418&&y>=65&&y<101){
        if(needsFreshBrowser()){
            if(netTask||webWait){set(form.issue,"Finish the current request first.");return;}
            startDialog(D_JOIN,"Allow internet","","","");return;
        }
        set(form.issue,toggleInternet());return;
    }
    if(bottom&&x<180&&internetAllowed()&&netTask!=NET_PROBE)checkInternet();
    else if(bottom&&x>=191&&x<365&&internetAllowed()&&radioAvailable()&&!radioPending&&netTask!=NET_PROBE)requestRadio(KW_SCAN,0);
}
