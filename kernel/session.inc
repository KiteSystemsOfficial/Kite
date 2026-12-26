// The active conversation occupies threads[HOME]. The other slots are
// swapped on demand, keeping lessons and tool state common to all rooms.
static U chatPicker,chatChoice,popup;
static Thread spareChat;
static char popLabel[160],popBody[640];
static U fileFilter,windowType,windowKey,windowLine,windowPin,windowTask;
static char windowInput[256],windowStatus[192],windowURL[310];
static U readerId,readerTurn,weatherKey,weatherWindow,readerScroll,readerAsk;
static char readerInput[320];
static char currentFolder[130];

static int canCorrect(Turn *r){
    if(!*r->q||*r->q=='/'||!*r->a)return 0;
    if(!eq(r->kind,"E4B")&&!eq(r->kind,"Learned")&&!eq(r->kind,"Corrected"))return 0;
    if(!eq(r->kind,"Learned"))return 1;
    int m=exact(r->q);
    return m<0||!lessonAt(m)->tool;
}
static void pop(const char *name,const char *body){
    set(popLabel,name);set(popBody,body);popup=1;redraw=1;
    *readerInput=0;readerScroll=readerAsk=readerTurn=0;windowKey=0;windowType=windowLine=windowPin=0;*windowInput=*windowURL=*windowStatus=0;
}
static void switchRoom(U target){
    Personal *u=&disk.user;
    if(thinking||webWait){set(hint,"Finish or stop the current answer first.");redraw=1;return;}
    if(target>=ROOM_COUNT){set(hint,"There are four conversation slots. Select an existing chat.");chatPicker=0;redraw=1;return;}
    if(target>u->roomCount)return;
    if(target!=u->roomIndex){
        suggestCommands=previewBuilt=0;*proposal=0;
        U before=u->roomIndex;
        Thread *swap=&u->rooms[target<before?target:target-1];
        // All rooms except the active one are kept in ascending index order.
        spareChat=*swap;
        if(before<target){for(U j=target-1;j>before;j--)u->rooms[j]=u->rooms[j-1];}
        else for(U j=target;j+1<before;j++)u->rooms[j]=u->rooms[j+1];
        u->rooms[before<target?before:before-1]=disk.threads[HOME];
        disk.threads[HOME]=spareChat;
        if(target==u->roomCount){
            clear(&disk.threads[HOME],sizeof(Thread));u->roomCount++;
            set(u->title[target],"Conversation ");numcat(u->title[target],target+1);
        }
        u->roomIndex=target;disk.generation++;
    }
    previewBuilt=0;*drafts[HOME]=0;caret[HOME]=0;terminalFile=attachment=0;
    popup=picker=chatPicker=scroll=scrollFile=0;*proposal=*hint=0;redraw=1;
}
static int roomCommand(const char *s){
    if(eq(s,"/new")||eq(s,"new chat")||eq(s,"start a new chat")){switchRoom(disk.user.roomCount);return 1;}
    if(eq(s,"/chats")){chatPicker=1;chatChoice=disk.user.roomIndex;redraw=1;return 1;}
    if(prefix(s,"/chat ")){
        if(digitsOnly(skip(s+6),disk.user.roomCount))switchRoom(number(skip(s+6))-1);
        else set(hint,"Use /chats to choose a conversation.");return 1;
    }
    if(prefix(s,"/title ")){
        set(disk.user.title[disk.user.roomIndex],skip(s+7));disk.generation++;return 1;
    }
    return 0;
}
