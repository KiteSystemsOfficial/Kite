// Landlock ABI 4 TCP access rights. Each worker sets its own subset before
// exec or reading requests. No privilege gain on subsequent exec.
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/resource.h>
enum { BIND_TCP=1,CONNECT_TCP=2,NET_PORT_RULE=2 };
static void restrictPorts(unsigned worker){
    struct {uint64_t files,net;} rules={0,BIND_TCP|CONNECT_TCP};
    struct {uint64_t access,port;} port;
    struct rlimit zero={0,0};
    if(setrlimit(RLIMIT_CORE,&zero)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0))_exit(119);
    // Arm64 Linux landlock_create_ruleset, add_rule, restrict_self.
    int fd=syscall(444,&rules,sizeof rules,0);
    if(fd<0)_exit(120);
    const unsigned list[]={53,80,443,2828};
    for(int j=0;j<4;j++){
        port.port=list[j];port.access=0;
        if(worker==1&&j==3)port.access=BIND_TCP;
        if(worker==1&&j<3)port.access=CONNECT_TCP;
        if(worker==2&&j==3)port.access=CONNECT_TCP;
        if(worker==3&&(j==0||j==2))port.access=CONNECT_TCP;
        if(port.access&&syscall(445,fd,NET_PORT_RULE,&port,0))_exit(121);
    }
    if(syscall(446,fd,0))_exit(122);
    close(fd);
    // A reserved, loopback-only bind confirms that the kernel enforces the
    // deny rules. No packets leave this VM, even during the startup check.
    int s=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(45000),.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    if(s<0||!bind(s,(struct sockaddr*)&a,sizeof a)||errno!=EACCES)_exit(123);
    close(s);
    printf("Kite / TCP rules active for worker %u\n",worker);
}
