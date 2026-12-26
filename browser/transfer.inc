// Separate UID 1000 worker. HTTPS only. Never use a shell or local file URL.
// The response can only enter the bounded return buffer. Downloads never run.
static unsigned fetchBytes(void){
    char url[1024];unsigned n=0;
    for(;n<1023&&bus->fetch[n];n++){
        char ch=bus->fetch[n];if(ch<=32||ch>126||ch=='\\'||ch=='"'||ch=='@')return 1;
        url[n]=ch;
    }
    url[n]=0;if(strncmp(url,"https://",8))return 1;
    const char *host=url+8;
    if(!*host||!strcspn(host,"/?#")||strspn(host,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=strcspn(host,"/?#"))return 1;
    size_t names=strcspn(host,"/?#");
    if(names>253||host[0]=='.'||host[names-1]=='.'||!memchr(host,'.',names)||
       strspn(host,"0123456789.")==names||!((host[names-1]|32)>='a'&&(host[names-1]|32)<='z'))return 1;
    int p[2];if(pipe2(p,O_CLOEXEC))return 2;
    pid_t pid=fork();
    if(pid==0){
        close(p[0]);dup2(p[1],1);close(p[1]);
        execl("/usr/bin/curl","curl","-q","--fail","--silent","--globoff","--ipv4","--noproxy","*","--location","--max-redirs","3",
              "--proto","=https","--proto-redir","=https","--connect-timeout","15","--max-time","65",
              "--max-filesize","32768","--cacert","/etc/ssl/certs/ca-certificates.crt","--url",url,(char*)0);
        _exit(127);
    }
    close(p[1]);if(pid<0){close(p[0]);return 2;}
    static unsigned char b[32769];n=0;
    while(n<sizeof b){
        ssize_t count=read(p[0],b+n,sizeof b-n);
        if(count<0&&errno==EINTR)continue;
        if(count<=0)break;
        n+=count;
    }
    close(p[0]);int status;
    if(waitpid(pid,&status,0)<0||!WIFEXITED(status))return 2;
    if(n>32768||WEXITSTATUS(status)==63)return 3;
    if(WEXITSTATUS(status)||!n)return 4;
    writeBytes(bus->bytes,b,n);bus->bytes[n]=0;bus->size=n;explicit_bzero(b,sizeof b);return 0;
}
static void transfers(void){
    for(;;){
        unsigned k=__atomic_load_n(&bus->job,__ATOMIC_ACQUIRE);
        if(k&&k!=bus->done){
            bus->size=0;
            bus->status=bus->net?fetchBytes():5;
            __atomic_store_n(&bus->done,k,__ATOMIC_RELEASE);
        }
        usleep(95000);
    }
}
