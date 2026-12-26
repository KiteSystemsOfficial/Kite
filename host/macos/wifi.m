// An optional VM device. The desktop owns selection and sign-in. Only the
// host can approve a change to the shared radio. A request names one row of
// a recent scan, never an arbitrary network or a system settings URL.
#define __STDC_WANT_LIB_EXT1__ 1
#import <AppKit/AppKit.h>
#import <CoreLocation/CoreLocation.h>
#import <CoreWLAN/CoreWLAN.h>
#import <Network/Network.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <string.h>
#include "radio_reply.h"
static int channel;
static KWSecret packet;
static size_t received;
static uint32_t approved,approvedVersion,approvedIndex;
static NSTimeInterval deadline;

static KWPage *linkPage;
static NSArray<CWNetwork *> *choices;
static uint32_t last,waiting,revision;
static NSTimeInterval scanned,asked,shown[KW_CLEAR];
static BOOL busy;
static CLLocationManager *locationAccess;
static dispatch_queue_t radio;
static uint32_t load(const uint32_t *p){return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static void store(uint32_t *p,uint32_t x){__atomic_store_n(p,x,__ATOMIC_RELEASE);}
static NSTimeInterval now(void){return NSProcessInfo.processInfo.systemUptime;}
static BOOL current(uint32_t seq){return seq&&load(&linkPage->request)==seq;}
static void discard(void){
    choices=nil;scanned=0;
    store(&linkPage->version,0);linkPage->count=0;
    memset(linkPage->rows,0,sizeof linkPage->rows);
}
static void resetReply(void){
    memset_s(&packet,sizeof packet,0,sizeof packet);received=0;
    approved=approvedVersion=approvedIndex=0;deadline=0;
    store(&linkPage->challenge,0);
}
static void finish(uint32_t seq,uint32_t status){
    resetReply();
    busy=NO;waiting=0;
    if(!current(seq)){discard();return;}
    store(&linkPage->status,status);
    store(&linkPage->reply,seq);
}
static uint8_t protection(CWNetwork *network){
    if([network supportsSecurity:kCWSecurityWPA3Transition])return SEC_MIXED;
    if([network supportsSecurity:kCWSecurityWPA3Personal])return SEC_THREE;
    if([network supportsSecurity:kCWSecurityWPA2Personal])return SEC_TWO;
    if([network supportsSecurity:kCWSecurityEnterprise]||
       [network supportsSecurity:kCWSecurityWPA2Enterprise]||
       [network supportsSecurity:kCWSecurityWPA3Enterprise])return SEC_MANAGED;
    if([network supportsSecurity:kCWSecurityOWE]||[network supportsSecurity:kCWSecurityOWETransition])return SEC_OWE;
    if([network supportsSecurity:kCWSecurityNone])return SEC_OPEN;
    return SEC_UNKNOWN;
}
static void scan(uint32_t seq){
    waiting=0;busy=YES;
    store(&linkPage->status,KW_WORK);
    dispatch_async(radio,^{@autoreleasepool {
        if(!current(seq)){dispatch_async(dispatch_get_main_queue(),^{finish(seq,KW_CANCEL);});return;}
        CWInterface *device=CWWiFiClient.sharedWiFiClient.interface;
        NSError *err=nil;
        NSSet<CWNetwork *> *found=device.powerOn?[device scanForNetworksWithName:nil error:&err]:nil;
        NSData *connected=device.ssidData;
        CWSecurity active=device.security;
        uint32_t result=!device?KW_UNAVAILABLE:!device.powerOn?KW_RADIO_OFF:
            (err||!found)?KW_FAILED:KW_LIST;
        NSArray *sorted=[found.allObjects sortedArrayUsingComparator:^NSComparisonResult(CWNetwork *a,CWNetwork *b){
            return [@(b.rssiValue) compare:@(a.rssiValue)];
        }];
        dispatch_async(dispatch_get_main_queue(),^{
            if(!current(seq)||result!=KW_LIST){finish(seq,result);return;}
            if(locationAccess.authorizationStatus!=kCLAuthorizationStatusAuthorizedAlways){finish(seq,KW_PERMISSION);return;}
            NSMutableArray *list=[NSMutableArray array];
            NSMutableSet *unique=[NSMutableSet set];
            for(CWNetwork *item in sorted){
                NSData *name=item.ssidData;
                if(!name.length||name.length>32)continue;
                uint8_t kind=protection(item);
                NSArray *key=@[name,@(kind)];
                if([unique containsObject:key])continue;
                [unique addObject:key];
                NSInteger db=item.rssiValue;
                KWEntry row={.length=(uint8_t)name.length,.security=kind,
                    .bars=db>=-55?4:db>=-67?3:db>=-75?2:1,.current=[connected isEqualToData:name]&&[item supportsSecurity:active]};
                [name getBytes:row.name length:name.length];
                linkPage->rows[list.count]=row;
                [list addObject:item];
                if(list.count==KW_MAX)break;
            }
            if(!list.count&&sorted.count){finish(seq,KW_PERMISSION);return;}
            choices=[list copy];scanned=now();
            if(!++revision)revision++;
            linkPage->count=(uint32_t)choices.count;
            store(&linkPage->version,revision);
            finish(seq,KW_LIST);
        });
    }});
}
static NSString *displayName(NSData *name){
    NSMutableString *out=[NSMutableString string];
    const uint8_t *b=name.bytes;
    for(NSUInteger i=0;i<name.length;i++){
        if(b[i]>=32&&b[i]<127&&b[i]!=92&&b[i]!=34)[out appendFormat:@"%c",b[i]];
        else [out appendFormat:@"\\x%02X",b[i]];
    }
    return out;
}
// This is the host permission boundary. No password or alternate network
// picker appears in this alert. A guest cannot confirm it via its input bus.
static BOOL confirm(uint32_t seq,NSString *title,NSString *detail){
    if(!current(seq))return NO;
    store(&linkPage->status,KW_APPROVE);
    NSAlert *alert=[NSAlert new];
    alert.messageText=title;
    alert.informativeText=detail;
    [alert addButtonWithTitle:@"Cancel"];
    [alert addButtonWithTitle:@"Allow"];
    alert.buttons.firstObject.keyEquivalent=@"\r";
    alert.buttons.lastObject.keyEquivalent=@"";
    alert.window.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    alert.window.level=NSModalPanelWindowLevel;
    NSRunningApplication *previous=NSWorkspace.sharedWorkspace.frontmostApplication;
    [NSApp activateIgnoringOtherApps:YES];
    NSTimeInterval until=now()+40;
    NSTimer *watch=[NSTimer timerWithTimeInterval:.2 repeats:YES block:^(NSTimer *t){
        (void)t;
        if(!current(seq)||now()>until)[NSApp abortModal];
    }];
    [NSRunLoop.mainRunLoop addTimer:watch forMode:NSModalPanelRunLoopMode];
    NSModalResponse answer=[alert runModal];
    [watch invalidate];
    if(NSApp.active)[previous activateWithOptions:0];
    return answer==NSAlertSecondButtonReturn&&current(seq)&&now()<=until;
}
static void powerOn(uint32_t seq){
    if(locationAccess.authorizationStatus!=kCLAuthorizationStatusAuthorizedAlways){
        finish(seq,KW_PERMISSION);return;
    }
    if(!confirm(seq,@"Allow Kite to turn on Wi-Fi?",@"This turns on the shared radio for the whole computer. It may reconnect to a known network.")){
        finish(seq,KW_CANCEL);return;
    }
    dispatch_async(radio,^{@autoreleasepool {
        CWInterface *device=CWWiFiClient.sharedWiFiClient.interface;
        BOOL ok=current(seq)&&device&&(device.powerOn||[device setPower:YES error:NULL]);
        dispatch_async(dispatch_get_main_queue(),^{finish(seq,ok?KW_POWERED:KW_FAILED);});
    }});
}
static void join(uint32_t seq,uint32_t version,uint32_t index){
    if(!choices||version!=revision||index>=choices.count||now()-scanned>=90){
        discard();finish(seq,KW_CHANGED);return;
    }
    if(locationAccess.authorizationStatus!=kCLAuthorizationStatusAuthorizedAlways){
        discard();finish(seq,KW_PERMISSION);return;
    }
    CWNetwork *choice=choices[index];
    NSData *name=choice.ssidData;
    if(!name.length||name.length>32){discard();finish(seq,KW_CHANGED);return;}
    uint8_t kind=protection(choice);
    if(kind<SEC_OPEN||kind>SEC_MIXED){finish(seq,KW_UNSUPPORTED);return;}
    NSArray *labels=@[@"",@"Open Wi-Fi",@"WPA2 Personal",@"WPA3 Personal",@"WPA2 / WPA3 Personal"];
    NSString *detail=[NSString stringWithFormat:@"Network “%@”\n%@\n\nAll apps on this computer will use the new Wi-Fi connection.%@",
        displayName(name),labels[kind],kind==SEC_OPEN?@" This network has no Wi-Fi encryption.":@""];
    if(!confirm(seq,@"Allow Kite to change this computer’s Wi-Fi?",detail)){
        finish(seq,KW_CANCEL);return;
    }
    if(now()-scanned>=90){discard();finish(seq,KW_CHANGED);return;}
    if(locationAccess.authorizationStatus!=kCLAuthorizationStatusAuthorizedAlways){
        discard();finish(seq,KW_PERMISSION);return;
    }
    approved=seq;approvedVersion=version;approvedIndex=index;deadline=now()+5;
    store(&linkPage->challenge,seq);
    store(&linkPage->status,KW_SEND);
}
static void receiveReply(void){
    uint32_t seq=approved;
    if(!current(seq)||now()>deadline||now()-scanned>=90||
       approvedVersion!=revision||approvedIndex>=choices.count){
        discard();finish(seq,KW_CHANGED);return;
    }
    if(locationAccess.authorizationStatus!=kCLAuthorizationStatusAuthorizedAlways){
        discard();finish(seq,KW_PERMISSION);return;
    }
    ssize_t n=recv(channel,(uint8_t*)&packet+received,sizeof packet-received,MSG_DONTWAIT);
    if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return;
    if(n<=0){finish(seq,KW_UNAVAILABLE);return;}
    received+=(size_t)n;
    if(received<sizeof packet)return;
    CWNetwork *choice=choices[approvedIndex];
    uint8_t kind=protection(choice);
    if(!validReply(&packet,seq,approvedVersion,approvedIndex,kind)){
        finish(seq,KW_FAILED);return;
    }
    NSString *pass=packet.length?[[NSString alloc] initWithBytes:packet.bytes length:packet.length encoding:NSASCIIStringEncoding]:nil;
    resetReply();
    if((!pass&&kind!=SEC_OPEN)||!current(seq)){finish(seq,KW_CANCEL);return;}
    store(&linkPage->status,KW_ASSOCIATING);
    dispatch_async(radio,^{@autoreleasepool {
        CWInterface *device=CWWiFiClient.sharedWiFiClient.interface;
        BOOL ok=device.powerOn&&kind==protection(choice)&&current(seq)&&
            [device associateToNetwork:choice password:pass error:NULL];
        BOOL confirmed=ok&&[device.ssidData isEqualToData:choice.ssidData];
        dispatch_async(dispatch_get_main_queue(),^{
            if(ok){discard();__atomic_add_fetch(&linkPage->route,1,__ATOMIC_RELEASE);}
            finish(seq,confirmed?KW_CONNECTED:ok?KW_CHANGED:kind==SEC_OPEN?KW_FAILED:KW_REJECTED);
        });
    }});
}
static void askForNetworkNames(void){
    [NSApp activateIgnoringOtherApps:YES];
    [locationAccess requestWhenInUseAuthorization];
}
static void authorize(uint32_t seq){
    if(!locationAccess)locationAccess=[CLLocationManager new];
    switch(locationAccess.authorizationStatus){
    case kCLAuthorizationStatusAuthorizedAlways:scan(seq);return;
    case kCLAuthorizationStatusNotDetermined:
        if(!waiting){
            waiting=seq;asked=now();store(&linkPage->status,KW_CONSENT);
            askForNetworkNames();
        }else if(now()-asked>90)finish(seq,KW_PERMISSION);
        return;
    default:finish(seq,KW_PERMISSION);return;
    }
}
static void pump(void){
    uint32_t seq=load(&linkPage->request);
    if(approved){receiveReply();return;}
    // Drop bytes received outside an approval window, including any delayed
    // response to a request cancelled while a sign-in was being processed.
    uint8_t stale[sizeof(KWSecret)];
    if(recv(channel,stale,sizeof stale,MSG_DONTWAIT)>0)
        memset_s(stale,sizeof stale,0,sizeof stale);
    if(waiting){
        if(waiting==seq){authorize(seq);return;}
        waiting=0;busy=NO;
    }
    if(busy)return;
    if(choices&&(now()-scanned>95||locationAccess.authorizationStatus!=kCLAuthorizationStatusAuthorizedAlways))discard();
    if(!seq||seq==last)return;
    uint32_t action=linkPage->action,version=linkPage->snapshot,index=linkPage->selection;
    if(!current(seq))return;
    last=seq;busy=YES;
    store(&linkPage->status,KW_WORK);
    if(action==KW_CLEAR){discard();finish(seq,KW_IDLE);return;}
    if(action>=KW_CLEAR||now()-shown[action]<1.0){finish(seq,KW_CANCEL);return;}
    shown[action]=now();
    switch(action){
        case KW_SCAN:discard();authorize(seq);return;
        case KW_JOIN:join(seq,version,index);return;
        case KW_POWER:powerOn(seq);return;
        default:finish(seq,KW_FAILED);return;
    }
}
// Explicit first-time setup. This path opens no radio or VM, reads no
// network names, requests no coordinates and cannot answer the OS prompt.
static int setupPermission(BOOL ask){
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    locationAccess=[CLLocationManager new];
    if(ask&&locationAccess.authorizationStatus==kCLAuthorizationStatusNotDetermined){
        askForNetworkNames();
        NSTimeInterval end=now()+70;
        while(now()<end&&locationAccess.authorizationStatus==kCLAuthorizationStatusNotDetermined){
            @autoreleasepool{
                [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.15]];
            }
        }
    }
    switch(locationAccess.authorizationStatus){
        case kCLAuthorizationStatusAuthorizedAlways:puts("Network name access allowed.");return 0;
        case kCLAuthorizationStatusNotDetermined:puts("Network name access pending.");return 0;
        default:puts("Network name access unavailable or declined.");return 0;
    }
}
int main(int argc,const char **argv){@autoreleasepool {
    if(argc==2&&!strcmp(argv[1],"--request-access"))return setupPermission(YES);
    if(argc==2&&!strcmp(argv[1],"--access-status"))return setupPermission(NO);
    if(argc!=3)return 1;
    char *end=NULL;
    long fd=strtol(argv[1],&end,10);
    struct stat st;
    if(!end||*end||fd<3||fd>65535||fstat((int)fd,&st)||!S_ISREG(st.st_mode)||st.st_size!=2097152)return 2;
    long rx=strtol(argv[2],&end,10);
    struct sockaddr_storage addr;
    socklen_t len=sizeof addr;
    if(!end||*end||rx<3||rx>65535||rx==fd||getpeername((int)rx,(struct sockaddr*)&addr,&len)||
       addr.ss_family!=AF_UNIX)return 2;
    channel=(int)rx;
    linkPage=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED,(int)fd,0);
    if(linkPage==MAP_FAILED)return 3;
    close((int)fd);
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    radio=dispatch_queue_create("org.kiteos.preview.radio",DISPATCH_QUEUE_SERIAL);
    dispatch_queue_t ticks=dispatch_queue_create("org.kiteos.preview.air",DISPATCH_QUEUE_SERIAL);
    nw_path_monitor_t monitor __attribute__((objc_precise_lifetime))=nw_path_monitor_create();
    nw_path_monitor_set_update_handler(monitor,^(nw_path_t path){
        uint32_t via=nw_path_get_status(path)!=nw_path_status_satisfied?PATH_DOWN:
            nw_path_uses_interface_type(path,nw_interface_type_wifi)?PATH_WIFI:
            nw_path_uses_interface_type(path,nw_interface_type_wired)?PATH_WIRED:PATH_OTHER;
        store(&linkPage->path,via);__atomic_add_fetch(&linkPage->route,1,__ATOMIC_RELEASE);
    });
    nw_path_monitor_set_queue(monitor,ticks);
    nw_path_monitor_start(monitor);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
        char c;
        while(read(STDIN_FILENO,&c,1)>0){}
        store(&linkPage->id,0);_exit(0);
    });
    dispatch_source_t heartbeat __attribute__((objc_precise_lifetime))=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,ticks);
    dispatch_source_set_timer(heartbeat,DISPATCH_TIME_NOW,NSEC_PER_SEC,100*NSEC_PER_MSEC);
    dispatch_source_set_event_handler(heartbeat,^{__atomic_add_fetch(&linkPage->heartbeat,1,__ATOMIC_RELEASE);});
    dispatch_resume(heartbeat);
    [NSTimer scheduledTimerWithTimeInterval:.1 repeats:YES block:^(NSTimer *t){(void)t;pump();}];
    store(&linkPage->id,KW_ID);puts("READY");fflush(stdout);
    [NSApp run];return 0;
}}
