// The guest fetches bounded HTTPS responses. This code never maps a URL to a device.
static U netTask,netSequence,netHour,netDay,netRoom;
static N netTimeout;
static char netPath[128],netURL[400],city[97],weatherRequest[320],region[100],bodyText[32769];
static const char *const week[]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
static const char *weatherName(U v){
    if(!v)return "Clear";if(v<3)return "Partly cloudy";if(v==3)return "Overcast";
    if(v<50)return "Fog";if(v<60)return "Drizzle";if(v<70)return "Rain";if(v<80)return "Snow";
    if(v<83)return "Showers";if(v<90)return "Snow showers";return "Thunderstorms";
}
static const char *jsonValue(const char *json,const char *key){
    const char *t=find(json,key);if(!t)return 0;
    t=skip(t+len(key));if(*t!=':')return 0;return skip(t+1);
}
static int coordinate(const char *start,const char *key,char *out,U cap){
    const char *p=jsonValue(start,key);if(!p)return 0;
    U k=0;if(*p=='-')k++;
    if(!digit(p[k]))return 0;
    while(digit(p[k])||p[k]=='.')k++;
    if(k>=cap)return 0;
    write_n(out,cap,p,k);return 1;
}
static int arrayValue(const char *json,const char *key,U which,char *out,U capacity){
    const char *v=jsonValue(json,key);if(!v||*v!='[')return 0;v++;
    while(which--){while(*v&&*v!=','&&*v!=']')v++;if(*v!=',')return 0;v++;}
    v=skip(v);if(*v=='"')v++;
    U i=0;while(v[i]&&v[i]!=','&&v[i]!=']'&&v[i]!='"'&&i+1<capacity)i++;
    write_n(out,capacity,v,i);return i&&!eq(out,"null");
}
static U weekday(const char *s){
    static const U k[]={0,3,2,5,0,3,5,1,4,6,2,4};
    U y=number(s),m=number(s+5),d=number(s+8);
    if(!m||m>12||y<1900||y>2200||!d||d>31)return 7;
    if(m<3)y--;
    return (y+y/4-y/100+y/400+k[m-1]+d)%7;
}
static int forecast(char *out,U cap,const char *raw){
    const char *data=jsonValue(raw,"\"hourly\"");if(!data)return 0;
    char date[22],temp[12],rain[10],code[10];
    U slot=netHour;
    if(!arrayValue(data,"\"time\"",0,date,sizeof date)||len(date)<16||weekday(date)>=7)return 0;
    if(netDay<7){
        U days=(netDay+7-weekday(date))%7;
        if(!days&&netHour<(currentTime/3600)%24)days=7;
        slot+=days*24;
    }else if(netDay==8)slot+=24;
    if(!arrayValue(data,"\"time\"",slot,date,sizeof date)||len(date)<16||weekday(date)>=7||
       !arrayValue(data,"\"temperature_2m\"",slot,temp,sizeof temp)||!arrayValue(data,"\"weather_code\"",slot,code,sizeof code))return 0;
    char msg[370]="";cat(msg,city);cat(msg,"   /   ");cat(msg,week[weekday(date)]);cat(msg,"  ");date[10]=' ';cat(msg,date);
    cat(msg,"\n");cat(msg,weatherName(number(code)));cat(msg,"   ");cat(msg,temp);cat(msg," C");
    if(arrayValue(data,"\"precipitation_probability\"",slot,rain,sizeof rain)){
        cat(msg,"   /   Precipitation ");cat(msg,rain);cat(msg,"%");
    }
    cat(msg,"\nOpen-Meteo  /  ");cat(msg,*region?region:"Local time");copy(out,cap,msg);return 1;
}
// The user-initiated connectivity check takes the same path as downloads.
// It never posts in chat, writes a file or interprets returned content.
enum { NET_PROBE=4 };
static U checkingAlone;
static void finishProbe(U success){
    netTask=0;
    if(checkingAlone&&fox&&!fox->target)service(1);
    checkingAlone=0;
    checkWireless();
    checkedAt=milliseconds();
    connectionResult=success&&internetAllowed()&&routeVersion()==checkedRoute?CHECK_OK:CHECK_FAILED;
    checkedRoute=routeVersion();
    trace(connectionResult==CHECK_OK?"Kite / HTTPS check passed":"Kite / HTTPS check unsuccessful");
    redraw=1;
}
static void netResult(const char *s){
    if(netTask==NET_PROBE){finishProbe(0);return;}
    if(netTask==3){
        if(netRoom==disk.user.roomIndex)post("Download",s,"Files");
        set(fileReply,s);set(webIssue,s);
        if(channel==HOME)pop("Files",s);
    }else{
        if(netRoom==disk.user.roomIndex){
            Thread *history=&disk.threads[HOME];int updated=0;
            for(U j=history->count;j>0;j--){Turn *t=&history->turns[j-1];
                if(eq(t->q,weatherRequest)&&eq(t->kind,"Weather")){
                    set(t->a,s);disk.generation++;updated=1;break;
                }
            }
            if(!updated)post(weatherRequest,s,"Weather");
        }
        if(channel==HOME&&netRoom==disk.user.roomIndex&&weatherWindow&&popup&&windowType==5){set(popBody,s);windowKey=weatherKey;}
    }
    netTask=0;redraw=1;
    if(fox&&!fox->target)service(1);
}
static void queueURL(const char *s,U kind){
    netTask=kind;
    if(!fox)enterBrowser();
    if(!fox){netResult(foxError);return;}
    U n=len(s);if(n>=sizeof fox->fetch){netResult("URL is too long.");return;}
    each(i,n+1)fox->fetch[i]=s[i];
    netTimeout=milliseconds()+180000;
    __atomic_store_n(&fox->job,++netSequence,__ATOMIC_RELEASE);
}
static void downloadRequest(const char *s,const char *dest){
    if(netTask){set(hint,"Finish the current transfer first.");return;}
    if(!internetAllowed()){
        set(hint,"Internet is off. Check Wi-Fi in Settings.");set(webIssue,hint);set(fileReply,hint);return;
    }
    if(!prefix(s,"https://")||!webAddress(s)||len(s)>=sizeof netURL||!unusedPath(dest)||disk.nfile>=NFILE){
        set(hint,"Check the HTTPS URL, folder, free space and filename.");set(webIssue,hint);return;
    }
    if(!review(RV_DOWNLOAD,s,dest,0))return;
    netRoom=disk.user.roomIndex;set(netURL,s);set(netPath,dest);
    set(hint,"Downloading to Kite Files...");set(webIssue,hint);queueURL(netURL,3);
}
static void weather(const char *request){
    if(netTask){set(hint,"A transfer is already active.");return;}
    if(!internetAllowed()){set(hint,"Internet is off. Check Wi-Fi in Settings.");return;}
    if(!review(RV_WEATHER,request,"Send the place name and coordinates to Open-Meteo",0))return;
    observeText(H_TOOL,"Weather forecast",0);
    if(request!=weatherRequest)set(weatherRequest,request);netRoom=disk.user.roomIndex;
    const char *p=find(request,"weather in ");p=p?p+11:prefix(request,"/weather ")?request+9:request;
    char arg[320];set(arg,skip(p));trim(arg);
    if(*arg&&arg[len(arg)-1]=='?')arg[len(arg)-1]=0;
    const char *at=find(arg," at "),*on=find(arg," on "),*end=arg+len(arg);
    if(at&&at<end)end=at;if(on&&on<end)end=on;
    const char *tomorrow=find(arg," tomorrow");if(tomorrow&&tomorrow<end)end=tomorrow;
    write_n(city,sizeof city,arg,end-arg);trim(city);
    if(*city>='a'&&*city<='z')*city-=32;
    if(!*city){post(request,"Use /weather followed by a place and optionally a time and weekday.","Weather");return;}
    netDay=tomorrow?8:7;each(j,7)if(token(arg,week[j]))netDay=j;
    netHour=currentTime/3600%24;
    if(at){
        const char *time=skip(at+4);netHour=number(time);
        if(!digit(*time)||netHour>=24){post(request,"Use an hour between 0 and 23.","Weather");return;}
        if(find(time,"am")&&netHour==12)netHour=0;
        if(find(time,"pm")&&netHour<12)netHour+=12;
    }
    char address[580]="https://geocoding-api.open-meteo.com/v1/search?name=";
    const char hex[]="0123456789ABCDEF";
    for(U j=0;city[j];j++){
        Byte c=city[j];char encoded[4]={'%',hex[c>>4],hex[c&15],0};cat(address,encoded);
    }
    cat(address,"&count=1");
    if(eq(city,"Sandringham"))cat(address,"&countryCode=AU");
    *region=0;pop("Weather","Checking the requested place and local time...");windowType=5;windowKey=weatherKey;weatherWindow=1;queueURL(address,1);
}
static void networkTick(void){
    if(!netTask)return;
    if(!fox||milliseconds()>=netTimeout){netResult("Network session closed or timed out.");return;}
    if(__atomic_load_n(&fox->done,__ATOMIC_ACQUIRE)!=netSequence)return;
    U n=fox->size;
    if(netTask==NET_PROBE){
        // Accept the exact Mozilla connectivity marker with an optional line ending.
        static const char expected[]="success";
        U ok=!fox->status&&n>=7&&n<=9&&routeVersion()==checkedRoute;
        if(ok){
            each(i,7)if(fox->bytes[i]!=(Byte)expected[i])ok=0;
            if(n>7&&fox->bytes[n-1]!='\n')ok=0;
            if(n==9&&fox->bytes[7]!='\r')ok=0;
        }
        finishProbe(ok);return;
    }
    if(fox->status||n>KFILE||!n){
        netResult(fox->status==3?"File exceeds Kite's 32 KiB limit.":fox->status==5?"Internet is off. Check Wi-Fi in Settings.":"No data returned. Check the network and address.");return;
    }
    int binary=0;
    each(i,n){Byte c=fox->bytes[i];if(!c||(c<32&&c!=9&&c!=10&&c!=13))binary=1;bodyText[i]=c;}
    bodyText[n]=0;
    if(netTask==3){
        if((n>=2&&bodyText[0]=='M'&&bodyText[1]=='Z')||
           (n>=4&&(Byte)bodyText[0]==127&&bodyText[1]=='E'&&bodyText[2]=='L'&&bodyText[3]=='F')||
           (n>=2&&bodyText[0]=='#'&&bodyText[1]=='!')){
            clear(bodyText,sizeof bodyText);recordSecurity(RV_DOWNLOAD,DENIED);
            netResult("Download blocked. This looks like a program or script.");return;
        }
        if(!unusedPath(netPath)||!store_file(netPath,binary?"Binary download. Use /recent for its size.":bodyText)){
            netResult("Could not save the download. Check the name and available space.");return;
        }
        Document *d=doc();fileRow=disk.nfile-1;changedFile(d->id);FileDetails *m=details(d->id,1);
        if(m){set(m->source,netURL);m->size=n;if(binary){m->flags=F_BINARY;each(j,n)m->binary[j]=bodyText[j];}}
        touchFile(d->id);if(channel==FILES)fileView(ALL_FILES);char msg[196]="Saved /home/files/";cat(msg,netPath);cat(msg,"   ");numcat(msg,n);cat(msg," B");
        netResult(msg);return;
    }
    if(netTask==1){
        char lat[24],lon[24],q[430]="https://api.open-meteo.com/v1/forecast?latitude=";
        if(!coordinate(bodyText,"\"latitude\"",lat,sizeof lat)||!coordinate(bodyText,"\"longitude\"",lon,sizeof lon)){
            netResult("I couldn't find that place. Try a city or suburb.");return;
        }
        const char *r=jsonValue(bodyText,"\"timezone\"");
        if(r&&*r=='"'){r++;const char *e=find(r,"\"");if(e)write_n(region,sizeof region,r,e-r);}
        cat(q,lat);cat(q,"&longitude=");cat(q,lon);
        cat(q,"&hourly=temperature_2m,precipitation_probability,weather_code&timezone=auto&forecast_days=8");
        queueURL(q,2);return;
    }
    char response[410];netResult(forecast(response,sizeof response,bodyText)?response:"There was no forecast at that time.");
}
