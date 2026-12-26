static const char *const radioLabels[]={"Other","Open","WPA2","WPA3","WPA2 / 3","Enterprise","Enhanced"};
static const char *scanMessage(void){
    if(radioPending==KW_JOIN){
        if(radioSent||airRead(&air->status)==KW_ASSOCIATING)return "Joining the network…";
        return "Confirm the change for this computer to continue.";
    }
    if(radioPending==KW_SCAN)return radioAvailable()&&airRead(&air->status)==KW_CONSENT?
        "Allow Location access to show nearby network names.":"Looking for nearby networks…";
    if(radioPending==KW_POWER)return "Waiting for Wi-Fi to turn on…";
    switch(radioResult){
        case KW_LIST:return radioCount?"Choose a network to join.":"No visible networks found. Try scanning again.";
        case KW_PERMISSION:return "Permission is needed to show network names.";
        case KW_RADIO_OFF:return "Wi-Fi is turned off.";
        case KW_UNAVAILABLE:return "The Wi-Fi adapter is unavailable.";
        case KW_CANCEL:return "Cancelled. No change was requested.";
        case KW_CHANGED:return "The network list expired. Scan again.";
        case KW_CONNECTED:return "Joined Wi-Fi. Test internet to check access.";
        case KW_FAILED:return "Couldn’t complete the request. Try again.";
        case KW_UNSUPPORTED:return "Only open and WPA2 or WPA3 Personal networks are supported.";
        case KW_REJECTED:return "Couldn’t join this network.";
        default:return "";
    }
}
static void radioName(const KWEntry *r,char *name){
    // Render exactly the same byte escapes as the trusted approval dialog.
    U at=0;
    each(j,r->length){
        U c=r->name[j];
        if(c>=32&&c<127&&c!=92&&c!=34)name[at++]=(char)c;
        else{ name[at++]=92;name[at++]='x';name[at++]="0123456789ABCDEF"[c>>4];name[at++]="0123456789ABCDEF"[c&15]; }
    }
    name[at]=0;
}
static void joinView(U x,U y,U dx){
    if(radioSelected>=radioCount)return;
    const KWEntry *r=radioRows+radioSelected;
    char name[129];radioName(r,name);
    outline(x,y+76,dx,56,12,border,bar);
    bold(x+16,y+91,name,ink,bar,dx-147);
    fine(x+dx-108,y+95,radioLabels[r->security],muted,bar,99);
    if(r->security==SEC_OPEN){
        bold(x,y+155,"This network is open",ink,card,dx);
        fine(x,y+189,"Anyone nearby may be able to see unencrypted traffic.",muted,card,dx);
    }else{
        fine(x,y+144,"Wi-Fi password",muted,card,dx);
        char hidden[KW_LIMIT+1]={0};each(i,radioInput.length)hidden[i]='*';
        inputLine(x,y+170,dx,hidden,radioInput.length,radioPending?"Connecting…":"Enter password",!radioPending);
    }
    fine(x,y+231,"Joining changes the Wi-Fi connection for this whole computer.",muted,card,dx);
    fine(x,y+267,*form.issue?form.issue:radioPending?scanMessage():
         r->security==SEC_OPEN?"Only join networks you trust.":"Kite keeps your password out of chat and learning history.",accent,card,dx);
    int started=radioPending&&airRead(&air->status)==KW_ASSOCIATING;
    pill(x+296,y+317,111,started?"Close":"Cancel",0);
    if(!radioPending)pill(x+420,y+317,168,"Join network",1);
}
static void nearbyView(U x,U y,U dx){
    fine(x,y+65,scanMessage(),muted,card,dx);
    for(U i=0;i<4&&form.offset+i<radioCount;i++){
        const KWEntry *r=radioRows+form.offset+i;
        char name[129];radioName(r,name);
        U top=y+94+i*44;
        outline(x,top,dx,40,10,r->current?accent:border,bar);
        each(k,4)roundRect(x+14+k*6,top+25-4*k,4,5+4*k,2,k<r->bars?ink:muted);
        typeset(x+51,top+9,name,ink,bar,7,dx-283);
        fine(x+dx-213,top+10,radioLabels[r->security],muted,bar,90);
        int ok=personalOrOpen(r->security);
        fine(x+dx-110,top+10,r->current?"Connected":ok?"Join":"Unavailable",ok?accent:muted,bar,103);
    }
    if(!radioCount){
        const char *heading=radioPending?"Waiting for Wi-Fi":radioResult==KW_PERMISSION?"Network names are private":
            radioResult==KW_RADIO_OFF?"Turn on Wi-Fi to scan":"No networks to display";
        const char *help=radioPending?"You can go back and keep using your existing connection.":
            radioResult==KW_PERMISSION?"Allow Location access for Kite Wi-Fi in Privacy & Security, then scan again. Kite doesn’t request your coordinates.":
            radioResult==KW_RADIO_OFF?"Turning on the shared radio affects this whole computer. You’ll be asked to confirm.":
            "Check that Wi-Fi is available, then scan again.";
        outline(x,y+109,dx,133,12,border,bar);
        typeset(x+18,y+127,heading,ink,bar,7,dx-36);
        smallWrap(x+18,y+162,dx-40,3,help,muted,bar,0,0);
    }
    if(radioCount>4){
        char page[45]="";numcat(page,form.offset/4+1);cat(page," of ");numcat(page,(radioCount+3)/4);
        fine(x,y+278,page,muted,card,140);
    }
    if(!radioPending&&radioAvailable()){
        if(form.offset)pill(x,y+317,104,"Previous",0);
        if(form.offset+4<radioCount)pill(x+114,y+317,84,"Next",0);
        pill(x+300,y+317,162,radioResult==KW_RADIO_OFF?"Turn on Wi-Fi":"Scan again",0);
    }
    pill(x+474,y+317,114,"Back",1);
}
static void connectionView(U x,U y,U dx){
    if(form.type==D_NETWORKS){nearbyView(x,y,dx);return;}
    if(form.type==D_JOIN&&form.menu){joinView(x,y,dx);return;}
    if(form.type==D_JOIN){
        bold(x,y+81,"Reopen Firefox with internet access?",ink,card,dx);
        smallWrap(x,y+127,dx,5,"Firefox started offline. Reopening it will close its current tabs and end the web session in Messages. Save any work before continuing.",muted,card,0,0);
        pill(x+296,y+317,111,"Cancel",0);
        pill(x+420,y+317,168,"Reopen Firefox",1);return;
    }
    U available=desk->hasNet,enabled=internetAllowed(),picker=radioAvailable();
    U result=lastResult(),testing=netTask==NET_PROBE;
    U down=enabled&&routeKind()==PATH_DOWN;
    U dot=down?muted:enabled&&result==CHECK_OK?0x67dca8:enabled?accent:muted;
    roundRect(x+1,y+79,10,10,5,dot);
    bold(x+24,y+70,connectionLabel(),ink,card,383);
    if(available)pill(x+418,y+65,170,enabled?"Go offline":"Allow internet",0);
    paint(x,y+115,dx,1,border);
    const char *link=!available?"No network adapter is attached.":!enabled?"Internet access is paused for Kite only.":
        !picker?"Virtual Ethernet uses this computer’s internet connection.":
        down?"Choose Find networks to connect to Wi-Fi.":
        "Kite and this computer share one network connection.";
    fine(x,y+133,link,muted,card,dx);
    outline(x,y+179,dx,81,12,border,bar);
    const char *state=!enabled?"Internet is off":testing?"Testing internet…":down?"Waiting for a network":result==CHECK_OK?"Internet verified":
        result==CHECK_FAILED?"Could not verify internet":"Internet access allowed";
    typeset(x+17,y+192,state,ink,bar,7,dx-34);
    const char *detail=!available?"Start Kite normally to enable internet access.":
        !enabled?"Kite can still use Gemma, your files and local tools.":testing?"Checking the secure connection to Mozilla…":
        down?"Connect to a network, then test internet access.":
        result==CHECK_OK?"Kite reached Mozilla over HTTPS within the last minute.":
        result==CHECK_FAILED?"Check your connection or sign in to the network, then try again.":
        "Select Test internet to check a secure connection to Mozilla.";
    fine(x+17,y+225,detail,muted,bar,dx-34);
    fine(x,y+275,*form.issue?form.issue:scanMessage(),accent,card,dx);
    if(enabled&&!testing)pill(x,y+317,180,result?"Test again":"Test internet",!down);
    if(enabled&&picker&&!testing&&!radioPending)pill(x+191,y+317,174,"Find networks",down);
    pill(x+478,y+317,110,"Done",!enabled);
}
