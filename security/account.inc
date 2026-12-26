// The account UI never writes to a chat buffer or to the journal.
// The passphrase is sent only to the KFS service.
enum { SECURITY_PANEL=1, NEW_PASSWORD, CONFIRM_PASSWORD, SIGN_IN };
static U accountView,protectedSession,failures;
static N lastActivity,retryAt;
static char passcode[97],firstPass[97],accountIssue[132];
static void forgetPass(void){
    volatile char *p=passcode,*q=firstPass;
    each(i,sizeof passcode){p[i]=0;q[i]=0;}
}
static void accountScreen(U view){
    if(view!=CONFIRM_PASSWORD)forgetPass();
    accountView=view;*accountIssue=0;redraw=1;editOnly=0;lastActivity=milliseconds();
}
static void securityView(void){
    if(accountView==SIGN_IN){
        startRaster(io.fb,io.width,io.height,io.pitch,io.bgr);
        w=io.width/density;h=io.height/density;
        bg=0x131521;accent=0xffab80;paint(0,0,w,h,bg);
    }else drawDesktop();
    dimBehind=0;
    U x=(w-640)/2,y=(h-420)/2;
    dialogFrame(x,y,640,420);x+=24;
    logo(x,y+21,1);
    bold(x+34,y+20,accountView==SIGN_IN?"Unlock Kite":accountView==SECURITY_PANEL?"Security":"Protect this profile",ink,card,480);
    if(accountView==SECURITY_PANEL){
        bold(x,y+75,badDisk?"Personal storage is read-only":protectedSession?"Personal storage is encrypted":mounted?"Personal storage is unencrypted":"Temporary session",ink,card,570);
        fine(x,y+107,protectedSession?"Kite locks after five minutes of inactivity. Locking closes Firefox.":mounted?"Use a passphrase to protect both recovery copies and enable locking.":"A marked personal drive is required to save a protected profile.",muted,card,585);
        if(mounted||protectedSession)pill(x,y+146,192,protectedSession?"Lock now":"Set passphrase",1);
        pill(x+209,y+146,201,"Erase private history",0);
        if(!desk->hasNet)fine(x+440,y+153,"Offline session",muted,card,150);
        else pill(x+425,y+146,164,desk->pausedNet?"Allow internet":"Go offline",0);
        bold(x,y+210,"Recent security events",ink,card,500);
        static const char *const state[]={"Asked","Allowed","Cancelled","Expired","Blocked","Locked","Unlocked"};
        if(!securityCount)fine(x,y+244,"No events this session. Only event types are recorded.",muted,card,560);
        for(U j=0;j<4&&j<securityCount;j++){
            SecurityEvent e=securityLog[(securityCount-1-j)%64];
            char line[128]="";numcat(line,e.at/1000);cat(line,"s    /    ");cat(line,state[e.event]);cat(line,"    /    ");cat(line,operationNames[e.kind]);
            fine(x,y+243+j*23,line,muted,card,570);
        }
        pill(x+460,y+355,130,"Done",0);
    }else{
        int login=accountView==SIGN_IN,confirm=accountView==CONFIRM_PASSWORD;
        bold(x,y+88,login?"Local owner":confirm?"Enter the same passphrase again":"Choose a new passphrase",ink,card,565);
        fine(x,y+122,login?"Use the passphrase for this Kite profile.":"Use 15 to 96 characters. Keep a separate copy somewhere safe.",muted,card,580);
        char hide[97]={0};each(i,len(passcode))hide[i]='*';
        inputLine(x,y+165,585,hide,len(hide),"Passphrase",1);
        if(!login)smallWrap(x,y+231,565,3,"Encryption rewrites both recovery copies. Back up first. Losing this passphrase can permanently lock you out.",muted,card,0,0);
        if(!login)pill(x+287,y+355,120,"Cancel",0);
        pill(x+417,y+355,172,login?"Unlock":confirm?"Encrypt profile":"Continue",1);
    }
    fine(x,y+322,accountIssue,accent,card,585);redraw=editOnly=0;
}
static void lockAccount(void){
    if(!protectedSession||accountView==SIGN_IN)return;
    if(pendingReview.kind)finishReview(0);
    if(thinking)cancelReply();
    stopIdle();closeDialog();clearPageAction();webAction=webWait=netTask=autoDraft=webDragging=0;
    *proposal=0;previewBuilt=suggestCommands=0;
    if(running)service(1);
    resetSites();clear(&phoneMessages,sizeof phoneMessages);clear(&browserMessages,sizeof browserMessages);
    clear(pageCopy,sizeof pageCopy);clear(webExcerpt,sizeof webExcerpt);
    clear(webLinks,sizeof webLinks);clear(pasteText,sizeof pasteText);
    *currentLink=*browserBar=*webSource=*suggested=0;popup=picker=chatPicker=0;
    commitDisk();request(D_LOCK);
    recordSecurity(0,LOCKED);accountScreen(SIGN_IN);trace("Kite / session locked");
}
static void submitPass(void){
    if(milliseconds()<retryAt){set(accountIssue,"Please wait before trying again.");return;}
    if(len(passcode)<15||!*skip(passcode)){set(accountIssue,"Use at least 15 characters.");return;}
    if(accountView==NEW_PASSWORD){
        set(firstPass,passcode);clear(passcode,sizeof passcode);accountScreen(CONFIRM_PASSWORD);return;
    }
    if(accountView==CONFIRM_PASSWORD&&!identicalURL(firstPass,passcode)){
        accountScreen(NEW_PASSWORD);set(accountIssue,"Passphrases did not match. Start again.");return;
    }
    U creating=accountView==CONFIRM_PASSWORD;
    desk->passLength=len(passcode);memcpy(desk->pass,passcode,desk->passLength);forgetPass();
    set(accountIssue,creating?"Encrypting both recovery copies...":"Checking your passphrase...");
    securityView();
    int ok=request(creating?D_CREATE:D_UNLOCK);
    clear(desk->pass,sizeof desk->pass);desk->passLength=0;
    protectedSession=desk->encrypted;
    if(ok){
        failures=retryAt=0;lastActivity=milliseconds();
        recordSecurity(0,UNLOCKED);accountScreen(creating?SECURITY_PANEL:0);
        trace(creating?"Kite / passphrase enabled":"Kite / session unlocked");return;
    }
    if(creating){
        accountScreen(SECURITY_PANEL);set(accountIssue,"Encryption failed. Keep your backup and check the drive.");return;
    }
    recordSecurity(0,DENIED);
    if(failures<6)failures++;
    retryAt=milliseconds()+(1000u<<failures);
    set(accountIssue,"Could not unlock. Check your passphrase or recovery copy.");trace("Kite / unlock declined");
}
static void securityInput(int k){
    int x=mx-(int)(w-640)/2-24,y=my-(int)(h-420)/2;
    int bottom=k==CLICK&&y>=355&&y<391;redraw=1;
    if(accountView==SECURITY_PANEL){
        if(k==27||(bottom&&x>=460&&x<590))accountScreen(0);
        else if(k==CLICK&&y>=146&&y<182){
            if(x>=0&&x<192){
                if(protectedSession)lockAccount();
                else if(mounted)accountScreen(NEW_PASSWORD);
            }else if(x>=209&&x<410){
                if(running||thinking||netTask||webWait)set(accountIssue,"Close Firefox and finish active requests first.");
                else{accountScreen(0);erasePrivateHistory();}
            }else if(x>=425&&x<589){
                if(desk->hasNet)set(accountIssue,toggleInternet());
            }
        }
        return;
    }
    if(accountView!=SIGN_IN&&(k==27||(bottom&&x>=287&&x<407))){accountScreen(SECURITY_PANEL);return;}
    U n=len(passcode);
    if(k==13||(bottom&&x>=417&&x<589))submitPass();
    else if(k==8&&n)passcode[n-1]=0;
    else if(k>=32&&k<127&&n<96){passcode[n]=k;passcode[n+1]=0;}
}
