// A portable virtual uplink with an optional wireless device.
// A link alone cannot establish that the internet is reachable.
#include "link_port.h"
enum { CHECK_NONE,CHECK_OK,CHECK_FAILED };
static U connectionResult,checkedRoute;
static N checkedAt;
static U wifiBeat;
static N wifiAlive;
static KWPage *const air=(KWPage*)KW_UI;
static U airRead(const uint32_t *p){return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static int radioAvailable(void){
    if(!desk->hasNet||!desk->wifiPort||airRead(&air->id)!=KW_ID)return 0;
    U beat=airRead(&air->heartbeat);
    if(beat!=wifiBeat){wifiBeat=beat;wifiAlive=milliseconds();}
    return beat&&milliseconds()-wifiAlive<6000;
}
static U routeVersion(void){return radioAvailable()?airRead(&air->route):0;}
static U routeKind(void){return radioAvailable()?airRead(&air->path):PATH_UNKNOWN;}
static int internetAllowed(void){return desk->hasNet&&!desk->pausedNet;}
static U lastResult(void){
    if(!internetAllowed()||routeVersion()!=checkedRoute||milliseconds()-checkedAt>=60000)
        connectionResult=CHECK_NONE;
    return connectionResult;
}
static void checkWireless(void){request(D_CHECK);}
static void initWireless(void){checkWireless();}
static const char *connectionLabel(void){
    if(!desk->hasNet)return "Offline session";
    if(desk->pausedNet)return "Internet paused";
    switch(routeKind()){
        case PATH_DOWN:return "No network connection";
        case PATH_WIFI:return "Shared Wi-Fi";
        case PATH_WIRED:return "Shared Ethernet";
        default:return "Shared network";
    }
}
static void wifiSummary(char *out,U cap){
    checkWireless();
    copy(out,cap,connectionLabel());
    if(internetAllowed()&&routeKind()!=PATH_DOWN){
        U result=lastResult();
        add(out,cap,result==CHECK_OK?"  /  HTTPS test passed":result==CHECK_FAILED?"  /  HTTPS test failed":"  /  Internet access allowed");
    }
    add(out,cap,"\n");
}
// Request IDs refer only to a fixed command and one entry in a short-lived
// list. No arbitrary target, network name or credential goes in the mailbox.
static U issueRadio(U action,U version,U row){
    if(!radioAvailable())return 0;
    U request=airRead(&air->request)+1;
    if(!request)request=1;
    air->action=action;air->snapshot=version;air->selection=row;
    __atomic_store_n(&air->request,request,__ATOMIC_RELEASE);
    return request;
}
static U radioRequestId,radioResult,radioCount,radioVersion,radioPending;
static KWEntry radioRows[KW_MAX];
static N radioWhen;
static KWSecret radioInput;
static U radioSent,radioSelected;
static void wipeRadioInput(void){
    volatile Byte *p=(volatile Byte*)&radioInput;
    each(i,sizeof radioInput)p[i]=0;
}
static int sendRadioInput(void){
    // Write an entire fixed-size reply once, only for the selected network
    // after explicit approval. The private UART is never used for logging.
    if(!radioAvailable()||radioSent||airRead(&air->request)!=radioRequestId||
       airRead(&air->version)!=radioVersion||radioSelected>=radioCount)return 0;
    radioInput.id=KW_ID;radioInput.request=radioRequestId;
    radioInput.snapshot=radioVersion;radioInput.selection=radioSelected;
    volatile U *tx=(volatile U*)KW_TX;
    const Byte *bytes=(const Byte*)&radioInput;
    each(i,sizeof radioInput)tx[0]=bytes[i];
    radioSent=1;wipeRadioInput();
    return 1;
}
static void forgetRadioKey(void){
    wipeRadioInput();
    radioSent=radioSelected=0;
    // A cancelled request must also supersede an outstanding approval
    // if the device heartbeat is temporarily delayed.
    if(radioRequestId&&desk->wifiPort){
        U seq=airRead(&air->request)+1;
        air->action=KW_CLEAR;air->snapshot=0;air->selection=0;
        __atomic_store_n(&air->request,seq?seq:1,__ATOMIC_RELEASE);
    }
    radioRequestId=radioResult=radioCount=radioVersion=radioPending=0;
    clear(radioRows,sizeof radioRows);
}
