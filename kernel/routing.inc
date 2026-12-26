// A reader is local content with user-selected subjects and an optional
// link. Matching never executes the document or automatically visits its URL.
static void openReader(U index,const char *q,int explain){
    Document *d=&disk.files[index];FileDetails *m=details(d->id,1);
    if(!m||!*m->topics){post("Reader","This reader is no longer installed.","Files");return;}
    observeReference(d->id,P_READER);observeText(H_READER,"Opened a local reader",0);
    U key=getKey(7,d->name);usedKey(key);touchFile(d->id);
    if(position(key)<0){temporary=key;expires=age+120;}
    pop(d->name,d->content);readerId=d->id;windowType=7;windowKey=key;
    set(windowURL,m->reference);
    if(!explain)return;
    readerAsk=1;
    U previous=attachment;attachment=d->id;
    if(e4bReady&&!thinking){post(q,"Reading the local reference...","LLM:E4B");startReply(HOME,q);}
    else{read_file(q,1);save_turn(thread(),q);disk.generation++;}
    readerTurn=thread()->count;
    attachment=previous;
}
static int installReference(const char *q){
    if(eq(q,"/readers")){
        char text[1025]="";each(i,disk.nfile){FileDetails *m=details(disk.files[i].id,0);
            if(m&&*m->topics){cat(text,disk.files[i].name);cat(text,"   ");cat(text,m->topics);cat(text,"\n");}}
        post(q,*text?text:"Use /install filename | topic, other topic | optional HTTPS link. The reader uses the local text.","Readers");return 1;
    }
    if(prefix(q,"/uninstall ")){
        int i=file_index(skip(q+11));if(i>=0){
            FileDetails *m=details(disk.files[i].id,1);*m->reference=*m->topics=0;
            each(j,NQUICK)if(disk.shortcuts[j].type==7&&eq(disk.shortcuts[j].arg,disk.files[i].name))unlist(j+1);
        }
        post(q,i>=0?"Removed reader registration. The text file is still in Files.":"Reader not found.","Readers");return 1;
    }
    if(!prefix(q,"/install "))return 0;
    if(eq(q,"/install Bible")||eq(q,"/install Bible reader")){
        const char *name="Bible reader";
        if(file_index(name)>=0){post(q,"That file already exists. Use /readers to see installed readers.","Readers");return 1;}
        const char *summary="Reading guide  /  Jesus and compassion\n\nLuke 10:25-37   The good Samaritan\nJesus tells of a traveller who helps an injured stranger. He presents mercy as a way to be a neighbour.\n\nMark 1:40-45   Healing and compassion\nJesus reaches out to a man living with a skin disease.\n\nMatthew 5:43-48   Love for enemies\nJesus asks his listeners to love even people who oppose them.\n\nLuke 15:11-32   Forgiveness\nA father welcomes a son who has returned home.\n\nThese are brief reading notes. The optional link opens Luke 10.";
        if(!store_file(name,summary)){post(q,notice,"Files");return 1;}
        Document *d=doc();FileDetails *m=details(d->id,1);
        set(m->topics,"jesus christ,jesus,bible,scripture,gospel,good samaritan,forgiveness");
        set(m->reference,"https://www.biblegateway.com/passage/?search=Luke%2010&version=KJV");
        touchFile(d->id);attachment=0;post(q,"Added a short local reading guide. Use /readers to see its topics.","Readers");
        openReader(file_index(name),"",0);return 1;
    }
    char name[128],topics[160];const char *s=skip(q+9),*a=find(s,"|");
    if(!a||a-s>=sizeof name){post(q,"Use /install file | subjects separated by commas | optional HTTPS link","Readers");return 1;}
    write_n(name,sizeof name,s,a-s);trim(name);int i=file_index(name);a=skip(a+1);
    const char *b=find(a,"|");if(!b)b=a+len(a);
    write_n(topics,sizeof topics,a,b-a);trim(topics);b=*b?skip(b+1):"";
    if(i<0||!*topics||(accessMode(disk.files[i].id)&F_BINARY)||(*b&&(!webAddress(b)||!prefix(b,"https://")||len(b)>299))){
        post(q,"Choose an existing text file, a subject and optionally an HTTPS link.","Readers");return 1;}
    FileDetails *m=details(disk.files[i].id,1);set(m->topics,topics);set(m->reference,b);
    post(q,"Reader installed. Its optional link stays closed until you select it.","Readers");
    openReader(i,"",0);return 1;
}
static U readerScore(const char *q,Document *d){
    FileDetails *m=details(d->id,0);if(!m||!*m->topics)return 0;
    const char *p=m->topics;U points=0;
    if(token(q,d->name))points+=85;
    while(*p){
        const char *to=find(p,",");if(!to)to=p+len(p);
        char key[100];write_n(key,sizeof key,p,to-p);if(*key==' '){const char *skipKey=skip(key);move_left(key,skipKey,len(skipKey)+1);}trim(key);
        if(len(key)>=2&&token(q,key))points+=40+len(key);
        p=*to?to+1:to;
    }
    if(points&&has_any(q,"passage|show me|read|look up|quote|chapter|find in|reader|verse"))points+=45;
    return points;
}
static int routeRequest(const char *q){
    if(installReference(q))return 1;
    if(*q=='/'||exact(q)>=0||prefix(q,"just answer")||has_any(q,"only in terminal|no web|offline only|don't search|do not search"))return 0;
    if(eq(q,"open files")||eq(q,"files")||eq(q,"show files")){changeTab(FILES);return 1;}
    if(eq(q,"open settings")||eq(q,"settings")||eq(q,"show settings")){changeTab(SETTINGS);return 1;}
    if(eq(q,"open messages")||eq(q,"messages")||eq(q,"open whatsapp")){changeTab(MAIL);return 1;}
    int direct=webAddress(q);
    int explicitSearch=prefix(q,"search for ")||prefix(q,"search the web for ")||prefix(q,"look online for ")||prefix(q,"go to ");
    if(direct||explicitSearch){
        const char *site=direct?q:skip(q+(prefix(q,"go to ")?6:prefix(q,"search for ")?11:prefix(q,"look online for ")?16:19));
        changeTab(WEB);requestWeb(site,SEARCH_WEB);return 1;
    }
    if(prefix(q,"open ")||prefix(q,"note ")||prefix(q,"task ")||prefix(q,"add ")||prefix(q,"teach ")||prefix(q,"call me ")||
       has_any(q,"my name|my notes|my files|settings|timer|focus|my tasks|my email|my password|remember|my address|my messages|my account|my phone|teach me|what can you do"))return 0;
    if(doc()&&has_any(q,"this file|attached|this text|in the file|in my document"))return 0;
    U high=0,choice=0;each(i,disk.nfile){U score=readerScore(q,&disk.files[i]);if(score>high){high=score;choice=i;}}
    int question=prefix(q,"what's ")||prefix(q,"who's ")||prefix(q,"how ")||prefix(q,"why ")||prefix(q,"who ")||prefix(q,"when ")||prefix(q,"where ")||prefix(q,"what ")||
        prefix(q,"explain ")||prefix(q,"tell me about ")||prefix(q,"show me ")||prefix(q,"find ");
    const char *subject=prefix(q,"show me ")?q+8:prefix(q,"tell me about ")?q+14:q;
    int personal=has_any(subject,"my|me|mine|we|our|myself|you|your|i|us|private|confidential|secret")||find(q,"@")||doc()||has_any(q,"address|phone number|access code|password|pin code|this file|this document|myself");
    int arithmeticHint=has_any(q,"calculate|calculator|plus|times|minus|divided|multiplied by")||find(q,"*")||find(q,"+")||find(q,"=");
    const char *expr=prefix(q,"what is ")?skip(q+8):prefix(q,"what's ")?skip(q+7):q;
    if((digit(*expr)||*expr=='('||*expr=='-')&&(find(expr,"/")||find(expr,"-")||find(expr,"%")||find(expr,"x")))arithmeticHint=1;
    U web=question&&!personal&&!arithmeticHint?30:0;
    if(web&&has_any(q,"latest|today|news|online|currently|website|live|current|recent|yesterday|price|this week"))web=300;
    if(high>web&&web<300){openReader(choice,q,1);return 1;}
    if(web){changeTab(WEB);requestWeb(q,SEARCH_WEB);return 1;}
    return 0;
}
