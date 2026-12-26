// Small UTF-8-safe bounded buffers, with ASCII case folding for English input.
typedef uint32_t U;
typedef int32_t I;
typedef unsigned char Byte;
#define each(i,n) for (U i=0;i<(U)(n);i++)
static U len(const char *s){U n=0;while(s[n])n++;return n;}
static int white(char c){return c==' '||c=='\r'||c=='\n'||c=='\t';}
static int digit(char c){return c>='0'&&c<='9';}
static char lower(char c){return c>='A'&&c<='Z'?c+32:c;}
static int alpha(char c){return lower(c)>='a'&&lower(c)<='z';}
static int word(char c){return digit(c)||alpha(c)||(Byte)c>=128;}
static int prefix(const char *s,const char *p){
    while(*p)if(lower(*s++)!=lower(*p++))return 0;
    return 1;
}
static int eq(const char *s,const char *t){return prefix(s,t)&&len(s)==len(t);}
static const char *find(const char *s,const char *t){for(;*s;s++)if(prefix(s,t))return s;return 0;}
static const char *skip(const char *s){while(white(*s))s++;return s;}
static void cut(char *s,U n){while(n&&((Byte)s[n]&192)==128)n--;s[n]=0;}
static void trim(char *s){U n=len(s);while(n&&white(s[n-1]))s[--n]=0;}
static void write_n(char *out,U size,const char *s,U limit){
    if(!size)return;
    U n=0;
    while(n+1<size&&n<limit&&s[n]){out[n]=s[n];n++;}
    if(n==limit||n+1==size)while(n&&((Byte)s[n]&192)==128)n--;
    out[n]=0;
}
static void copy(char *d,U size,const char *s){write_n(d,size,s,~0u);}
#define set(d,s) copy((d),sizeof(d),(s))
static void add(char *d,U size,const char *s){U n=len(d);copy(d+n,size-n,s);}
#define cat(d,s) add((d),sizeof(d),(s))
static void clear(void *dst,U n){Byte *d=dst;each(i,n)d[i]=0;}
static void move_left(void *to,const void *from,U n){Byte *d=to;const Byte *p=from;each(i,n)d[i]=p[i];}
static U number(const char *s){U n=0;while(digit(*s)&&n<10000000)n=n*10+*s++-'0';return n;}
static char *decimal(U n,char *tail){*--tail=0;do{*--tail='0'+(n%10);n/=10;}while(n);return tail;}
#define numcat(d,n) do{char tmp_[16];cat(d,decimal((U)(n),tmp_+16));}while(0)
static U fnv(const char *s,U n){U h=2166136261u;each(i,n)h=(h^(Byte)s[i])*16777619u;return h;}
static void normalize(const char *s,char *d,U cap){
    U n=0;int space=0;
    while(*s&&n+2<cap){
        if(word(*s)){if(space&&n)d[n++]=' ';space=0;d[n++]=lower(*s);}
        else if(*s!='\'')space=1;
        s++;
    }
    d[n]=0;
}
static int token(const char *s,const char *what){
    U n=len(what);const char *p=s;
    while((p=find(p,what))){if((p==s||!word(p[-1]))&&!word(p[n]))return 1;p++;}
    return 0;
}
