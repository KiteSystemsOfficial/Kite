// Run as the same non-root user as Firefox. Loopback is wholly inside the VM.
// A fixed script can read text or insert a draft. No web, model or host data
// is interpolated into any script source, capability, port or filename.
#include <sys/socket.h>
#include <sys/time.h>
static char message[128*1024];
static int allBytes(int sock,char *s,unsigned n){
    while(n){int k=read(sock,s,n);if(k<=0)return 0;s+=k;n-=k;}
    return 1;
}
static int receiveMessage(int sock){
    char c;unsigned n=0;
    for(;;){
        if(!allBytes(sock,&c,1))return 0;
        if(c==':')break;
        if(c<'0'||c>'9'||n>=sizeof message)return 0;
        n=10*n+c-'0';
    }
    if(!n||n>=sizeof message||!allBytes(sock,message,n))return 0;
    message[n]=0;return 1;
}
static int sendMessage(int sock,const char *body){
    char head[24];int n=snprintf(head,sizeof head,"%zu:",strlen(body));
    if(write(sock,head,n)!=n)return 0;
    size_t left=strlen(body);
    while(left){int k=write(sock,body,left);if(k<=0)return 0;left-=k;body+=k;}
    return receiveMessage(sock);
}
static int openReader(void){
    int sock=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    if(sock<0)return -1;
    struct timeval t={300,0};
    setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);
    setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK),.sin_port=htons(2828)};
    if(!connect(sock,(void*)&a,sizeof a)&&receiveMessage(sock)&&strstr(message,"marionetteProtocol")&&
       sendMessage(sock,"[0,1,\"WebDriver:NewSession\",{\"capabilities\":{\"alwaysMatch\":{\"pageLoadStrategy\":\"none\"}}}]")&&
       strstr(message,"[1,1,null,"))return sock;
    close(sock);return -1;
}
static int hx(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;}
#include "script.h"
static unsigned readingSlot;
static int runPage(int sock,int mode){
    static char request[17000];
    char who[724]={0};char arg[3100];unsigned k=0;
    const char *hex="0123456789ABCDEF";
    if(mode==2)for(int i=0;i<1024&&bus->compose[i];i++){
        unsigned char c=bus->compose[i];
        if(c<32||c==127)c=' ';
        arg[k++]='%';arg[k++]=hex[c>>4];arg[k++]=hex[c&15];
    }
    arg[k]=0;
    if(mode==2){
        k=0;for(int i=0;i<239&&bus->expected[i];i++){
            unsigned char c=bus->expected[i];
            who[k++]='%';who[k++]=hex[c>>4];who[k++]=hex[c&15];
        }
    }
    int n=snprintf(request,sizeof request,"[0,2,\"WebDriver:ExecuteScript\",{\"args\":[\"%s\",\"%s\",\"%s\"],\"newSandbox\":true,\"sandbox\":\"kite\",\"script\":%s}]",
        mode==1?"message":mode==2?"insert":mode==3?"location":mode==4?"recipient":"page",arg,who,PAGE_SCRIPT);
    if(n<0||n>=sizeof request)return 0;
    if(!sendMessage(sock,request))return -1;
    if(strncmp(message,"[1,2,null,",10))return 0;
    if(mode==2)return strstr(message,"\"DRAFTED\"")!=NULL;
    char *p=strstr(message,"\"KITEPAGE");if(!p)return 0;
    p+=9;
    static char decoded[36000];unsigned count=0;
    while(*p&&*p!='"'&&count<sizeof decoded-1){
        unsigned char c=*p++;
        if(c=='%'){
            if(!p[0]||!p[1]||hx(*p)<0||hx(p[1])<0)return 0;
            c=16*hx(*p)+hx(p[1]);p+=2;
        }
        if(c>=32||c=='\n')decoded[count++]=c;
    }
    decoded[count]=0;
    char *a=strchr(decoded,'\n');if(!a)return 0;
    *a++=0;char *b=strchr(a,'\n');if(!b)return 0;*b++=0;
    if(strlen(decoded)>=1024||strlen(a)>=1024||!*b)return 0;
    if(mode==4){
        if(strlen(b)>=sizeof bus->recipient||!strcmp(b,"-"))*b=0;
        if(!compareString(bus->recipient,b))return 1;
        publish(&bus->recipientSeq);
        writeString(bus->recipient,b);
        publish(&bus->recipientSeq);return 1;
    }
    if(mode==3){
        if(strlen(b)>=sizeof bus->liveTitle)return 0;
        if(bus->locationSeq&&readingSlot==bus->locationSlot&&
           !compareString(decoded,bus->liveURL)&&!compareString(b,bus->liveTitle))return 1;
        publish(&bus->locationSeq);
        bus->locationSlot=readingSlot;
        writeString(bus->liveURL,decoded);writeString(bus->liveTitle,b);
        publish(&bus->locationSeq);
        return 1;
    }
    writeString(bus->url,decoded);writeString(bus->link,a);
    size_t size=strnlen(b,sizeof bus->text-1);
    writeBytes(bus->text,b,size);bus->text[size]=0;return 1;
}
static int handleValue(char *to,const char *key){
    char *p=strstr(message,key);if(!p)return 0;p+=strlen(key);
    size_t n=strspn(p,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_{}");
    if(!n||n>96||p[n]!='"')return 0;
    memcpy(to,p,n);to[n]=0;return 1;
}
static int goTo(int sock,const char *url){
    char packet[1250];
    // The one internal start page is the only non-web destination.
    if(strcmp(url,"file:///welcome.html")&&strncmp(url,"https://",8)&&strncmp(url,"http://",7))return 0;
    if(strlen(url)>1023)return 0;
    for(const char *s=url;*s;s++)if(*s<33||*s>126||*s=='"'||*s=='\\')return 0;
    snprintf(packet,sizeof packet,"[0,3,\"WebDriver:Navigate\",{\"url\":\"%s\"}]",url);
    return sendMessage(sock,packet)&&!strncmp(message,"[1,3,null,",10);
}
static int windowFor(int sock,unsigned target,char handles[][100]){
    char packet[320];int first=0;
    if(!handles[0][0]){
        if(!sendMessage(sock,"[0,7,\"WebDriver:GetWindowHandle\",{}]")||!handleValue(handles[0],"\"value\":\""))return 0;
    }
    if(!handles[target-1][0]){
        if(!sendMessage(sock,"[0,8,\"WebDriver:NewWindow\",{\"type\":\"tab\",\"focus\":true}]")||
           !handleValue(handles[target-1],"\"handle\":\""))return 0;
        first=1;
    }
    snprintf(packet,sizeof packet,"[0,9,\"WebDriver:SwitchToWindow\",{\"handle\":\"%s\",\"focus\":true}]",handles[target-1]);
    if(!sendMessage(sock,packet)||strncmp(message,"[1,9,null,",10))return 0;
    if(first&&target==2&&!goTo(sock,"https://web.whatsapp.com/")){handles[1][0]=0;return 0;}
    if(first&&target>2&&!goTo(sock,"file:///welcome.html"))return 0;
    return 1;
}
static void pageReader(void){
    signal(SIGPIPE,SIG_IGN);
    int sock=-1;
    char handles[FOX_TABS+1][100]={{0}};
    unsigned cycle=0;
    while(!bus->paint)usleep(100000);
    for(;;){
        if(sock<0){
            sock=openReader();
            if(sock<0){usleep(500000);continue;}
            puts("Kite browser / local page reader ready");bus->reader=1;if(!bus->visible)bus->visible=1;
        }
        unsigned target=bus->target==2?2:1;
        unsigned slot=bus->slot;if(slot>=FOX_TABS)slot=0;
        readingSlot=slot;
        if(target!=bus->visible||slot!=bus->readySlot){
            bus->visible=3;
            if(!windowFor(sock,target==2?2:slot?slot+2:1,handles)){bus->visible=3;usleep(1000000);continue;}
            usleep(300000);bus->readySlot=slot;bus->visible=target;cycle=0;
            puts(target==2?"Kite / Messages surface":"Kite / browser surface");
        }
        unsigned nav=__atomic_load_n(&bus->navigate,__ATOMIC_ACQUIRE);
        if(target==1&&nav&&nav!=bus->loaded&&slot==bus->navSlot){
            char dest[1024];for(int i=0;i<1024;i++)dest[i]=bus->address[i];dest[1023]=0;
            if(!goTo(sock,dest))fprintf(stderr,"Kite / navigation error\n");
            __atomic_store_n(&bus->loaded,nav,__ATOMIC_RELEASE);cycle=0;
        }
        unsigned q=__atomic_load_n(&bus->query,__ATOMIC_ACQUIRE);
        if(q&&q!=bus->reply){
            unsigned mode=bus->mode;
            int ok=((mode==1&&target==2)||(mode==0&&target==1&&slot==bus->readSlot))?runPage(sock,mode):0;
            if(ok<0){close(sock);sock=-1;bus->reader=0;continue;}
            if(!ok)bus->text[0]=bus->url[0]=bus->link[0]=0;
            __atomic_store_n(&bus->reply,q,__ATOMIC_RELEASE);
        }
        q=__atomic_load_n(&bus->insert,__ATOMIC_ACQUIRE);
        if(q&&q!=bus->inserted){
            bus->inputResult=target==2&&runPage(sock,2)>0;
            clearBytes(bus->compose,sizeof bus->compose);
            clearBytes(bus->expected,sizeof bus->expected);
            __atomic_store_n(&bus->inserted,q,__ATOMIC_RELEASE);
        }
        if(!(cycle++%6)&&runPage(sock,target==1?3:4)<0){
            close(sock);sock=-1;bus->reader=0;
        }
        usleep(90000);
    }
}
