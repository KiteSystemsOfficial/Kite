// Fixed-point expression parser. Checked limits keep results predictable on RV32.
typedef int64_t Wide;
#define SCALE 10000LL
#define MAXVAL 2000000000LL
static const char *cursor;
static int invalid;
static Wide range(Wide n){if(n>MAXVAL||n< -MAXVAL){invalid=1;return 0;}return n;}
static char peek(void){cursor=skip(cursor);return *cursor;}
static Wide sum(int level);
static Wide atom(int level){
    if(level>28){invalid=1;return 0;}
    if(peek()=='-'||peek()=='+'){int neg=*cursor++=='-';Wide x=atom(level+1);return neg?-x:x;}
    if(peek()=='('){cursor++;Wide x=sum(level+1);if(peek()!=')')invalid=1;else cursor++;return x;}
    Wide x=0,div=1000;int digits=0;
    while(digit(*cursor)){x=range(10*x+(*cursor++-'0')*SCALE);digits++;}
    if(*cursor=='.'){cursor++;while(digit(*cursor)){if(!div)invalid=1;x+=div*(*cursor++-'0');div/=10;digits++;}}
    if(!digits)invalid=1;
    if(*cursor=='%'){cursor++;x/=100;}
    return range(x);
}
static Wide product(int level){
    Wide n=atom(level);
    while(!invalid&&(peek()=='*'||peek()=='/')){
        char op=*cursor++;Wide v=atom(level);
        if(op=='*')n=range(n*v/SCALE);
        else if(v)n=range(n*SCALE/v);
        else invalid=2;
    }return n;
}
static Wide sum(int level){
    Wide n=product(level);
    while(!invalid&&(peek()=='+'||peek()=='-')){char op=*cursor++;Wide v=product(level);n=range(op=='+'?n+v:n-v);}
    return n;
}
static int calculate(const char *expr,char *out,U cap){
    cursor=expr;invalid=0;Wide n=sum(0);if(peek())invalid=1;
    if(invalid){copy(out,cap,invalid==2?"Division by zero is undefined.":"Try (12 + 6) * 3. Use up to four decimal places and values within ±200,000.");return 0;}
    char str[48]="";if(n<0){cat(str,"-");n=-n;}numcat(str,n/SCALE);
    int frac=n%SCALE;
    if(frac){cat(str,".");for(int d=1000;frac;d/=10){char t[2]={'0'+frac/d,0};cat(str,t);frac%=d;}}
    copy(out,cap,str);return 1;
}
