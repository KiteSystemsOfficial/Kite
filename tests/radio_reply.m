// Offline macOS unit test. Compile the real parser against a fake radio.
// No live CWInterface, system prompt or credential store is used here.
#define __STDC_WANT_LIB_EXT1__ 1
#import <AppKit/AppKit.h>
#import <CoreWLAN/CoreWLAN.h>
#import <CoreLocation/CoreLocation.h>
#include <assert.h>

static unsigned calls;
@interface FakeWiFi : NSObject
+ (instancetype)sharedWiFiClient;
- (CWInterface *)interface;
@end
@implementation FakeWiFi
+ (instancetype)sharedWiFiClient {return [self new];}
- (CWInterface *)interface {return (id)self;}
- (CLAuthorizationStatus)authorizationStatus {return kCLAuthorizationStatusAuthorizedAlways;}
- (BOOL)powerOn {return YES;}
- (NSData *)ssidData {return [@"Sample only" dataUsingEncoding:NSASCIIStringEncoding];}
- (BOOL)supportsSecurity:(CWSecurity)mode {return mode==kCWSecurityWPA2Personal;}
- (BOOL)associateToNetwork:(CWNetwork *)net password:(NSString *)key error:(NSError **)error {
    (void)error;
    assert([net isKindOfClass:FakeWiFi.class]);
    assert([key isEqualToString:@"test1234"]);
    calls++;
    return YES;
}
@end
#define CWWiFiClient FakeWiFi
#define main adapterMain
#include "../host/macos/wifi.m"
#undef main
#undef CWWiFiClient
static KWPage page;
static int writer;
static void arm(uint32_t seq){
    assert(!calls);
    approved=seq;approvedVersion=revision=3;approvedIndex=0;
    page.request=page.challenge=seq;
    page.status=KW_SEND;busy=YES;
    choices=@[(id)[FakeWiFi new]];scanned=now();deadline=now()+5;
}
static void clean(void){
    KWSecret blank={0};
    assert(!memcmp(&packet,&blank,sizeof packet));
    assert(!received&&!page.challenge&&!approved);
}
int main(void){@autoreleasepool {
    KWSecret key={.id=KW_ID,.request=1,.snapshot=3,.selection=0,.length=8,.bytes="test1234"};
    assert(validReply(&key,1,3,0,SEC_TWO));
    assert(validReply(&key,1,3,0,SEC_THREE));
    assert(!validReply(&key,1,3,0,SEC_OPEN));
    assert(!validReply(&key,1,3,0,SEC_MANAGED));
    assert(!validReply(&key,1,3,1,SEC_TWO));
    assert(!validReply(&key,1,2,0,SEC_TWO));
    KWSecret other=key;other.length=255;assert(!validReply(&other,1,3,0,SEC_TWO));
    other=key;other.bytes[50]='x';assert(!validReply(&other,1,3,0,SEC_TWO));
    other=key;other.bytes[4]=0;assert(!validReply(&other,1,3,0,SEC_TWO));
    other=key;other.length=0;memset(other.bytes,0,sizeof other.bytes);
    assert(validReply(&other,1,3,0,SEC_OPEN));
    int fds[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fds));
    writer=fds[0];channel=fds[1];
    linkPage=&page;locationAccess=(id)[FakeWiFi new];
    radio=dispatch_queue_create("test.kite.fixture",DISPATCH_QUEUE_SERIAL);
    arm(1);assert(write(writer,&key,9)==9);pump();assert(received==9);
    page.request++;pump();clean();assert(!calls);
    arm(2);assert(write(writer,&key,sizeof key)==sizeof key);pump();
    clean();assert(!calls&&page.status==KW_FAILED);
    arm(3);deadline=now()-1;pump();clean();assert(!calls&&page.status==KW_CHANGED);
    arm(4);key.request=4;assert(write(writer,&key,17)==17);pump();
    assert(received==17&&!calls);
    assert(write(writer,(unsigned char*)&key+17,sizeof key-17)==sizeof key-17);pump();
    clean();assert(page.status==KW_ASSOCIATING);
    dispatch_async(radio,^{
        dispatch_async(dispatch_get_main_queue(),^{
            assert(calls==1&&page.reply==4&&page.status==KW_CONNECTED);
            assert(!choices&&page.version==0);
            clean();close(writer);close(channel);
            puts("PASS  Device validation, expired, cancelled, stale, malformed and split replies. One approved handoff to a simulated Wi-Fi interface.");
            exit(0);
        });
    });
    dispatch_main();
}}
