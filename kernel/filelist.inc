// File IDs are stable across moves. Paths in the UI start at /home.
// The older /home/files namespace remains available to commands.
enum { ALL_FILES, RECENT_FILES, NETWORK_FILES, FOLDERS, IN_FOLDER, F_HOME, F_ROOT, F_SYSTEM, F_MEMORY };
enum { FOLDER_ROW=NFILE, HOME_ROW=NFILE+NFOLDER,SYSTEM_ROW,MEMORY_ROW };
static U fileRows[NFOLDER+NFILE],fileCount,fileCursor,fileFirst,fileMenu,fileFocus,filePreview,fileScroll,menuPick,chatScroll;
static char filterName[128],addressText[155],fileUI[200],pasteText[1025],fileAsk[1025];
static const char *shortName(const char *s){
    const char *r=s;
    while(*s){if(*s=='/')r=s+1;s++;}
    return r;
}
static void fileAddress(char *out,U cap){
    static const char *places[]={"All files","Recent","Network","Folders","/home/","/home","/","/system","/memory"};
    copy(out,cap,places[fileFilter]);
    if(fileFilter==IN_FOLDER){add(out,cap,currentFolder);U n=len(out);if(n&&out[n-1]=='/')out[n-1]=0;}
}
static const char *rowName(U id){
    if(id==HOME_ROW)return "home";
    if(id==SYSTEM_ROW)return "system";
    if(id==MEMORY_ROW)return "memory";
    if(id>=NFILE){const char *name=disk.user.folders[id-NFILE];return fileFilter==FOLDERS?name:shortName(name);}
    const char *name=disk.files[id].name;
    return fileFilter==IN_FOLDER||fileFilter==F_HOME?shortName(name):name;
}
static void selectRow(U position,int opened){
    if(position>=fileCount)return;
    fileCursor=position;fileScroll=chatScroll=scrollFile=0;*fileReply=*fileUI=*fileAsk=0;redraw=1;filePreview=0;
    if(fileFilter==F_SYSTEM||fileFilter==F_MEMORY||fileRows[position]>=NFILE)return;
    fileRow=fileRows[position];
    U id=disk.files[fileRow].id;byId("attach",id,0);filePreview=id;
    FileHistory *f=historyFor(id,0);if(f){set(fileReply,f->latest.a);set(fileAsk,f->latest.q);}
    if(opened){touchFile(id);observeReference(id,P_DOC);observeText(H_FILE,"Opened a document",0);}
}
static int inCurrent(const char *path){
    const char *parent=fileFilter==F_HOME?"":currentFolder;
    return prefix(path,parent)&&!find(path+len(parent),"/");
}
static int visibleRow(U id){return !*filterName||find(rowName(id),filterName);}
static void listFiles(void){
    fileCount=fileCursor=fileFirst=scrollFile=fileScroll=chatScroll=filePreview=0;
    *fileReply=*fileAsk=0;redraw=1;
    if(fileFilter==F_SYSTEM||fileFilter==F_MEMORY)return;
    U pick=0;
    if(fileFilter==F_ROOT){
        for(U z=HOME_ROW;z<=MEMORY_ROW;z++)if(visibleRow(z))fileRows[fileCount++]=z;
        return;
    }
    if(fileFilter==F_HOME||fileFilter==IN_FOLDER||fileFilter==FOLDERS){
        each(i,disk.user.folderCount)if((fileFilter==FOLDERS||inCurrent(disk.user.folders[i]))&&visibleRow(NFILE+i))
            fileRows[fileCount++]=NFILE+i;
        if(fileFilter==FOLDERS)return;
    }
    each(i,disk.nfile){
        Document *d=&disk.files[i];FileDetails *m=details(d->id,1);
        if(fileFilter==NETWORK_FILES&&(!m||!*m->source))continue;
        if((fileFilter==IN_FOLDER||fileFilter==F_HOME)&&!inCurrent(d->name))continue;
        if(!visibleRow(i))continue;
        U k=fileCount++;
        if(fileFilter==RECENT_FILES&&m)while(k){
            FileDetails *prev=details(disk.files[fileRows[k-1]].id,0);
            if(!prev||prev->when>=m->when)break;
            fileRows[k]=fileRows[k-1];k--;
        }
        fileRows[k]=i;
        if((fileFilter==ALL_FILES||fileFilter==F_HOME)&&i==fileRow)pick=k;
    }
    selectRow(pick,0);
}
static void fileView(U which){
    fileFilter=which;fileMenu=fileFocus=menuPick=0;*filterName=*fileUI=0;
    if(which!=IN_FOLDER)*currentFolder=0;
    listFiles();
}
static int goFolder(const char *name){
    char path[152];set(path,skip(name));trim(path);
    U n=len(path);if(n>1&&path[n-1]=='/')path[n-1]=0;
    if(eq(path,"/"))fileView(F_ROOT);
    else if(eq(path,"/home")||eq(path,"/home/files")||!*path)fileView(F_HOME);
    else if(eq(path,"/system"))fileView(F_SYSTEM);
    else if(eq(path,"/memory"))fileView(F_MEMORY);
    else{
        const char *q=prefix(path,"/home/files/")?path+12:prefix(path,"/home/")?path+6:path;
        int folder=folderIndex(q);
        if(folder<0){set(fileUI,"Folder not found.");redraw=1;return 0;}
        set(currentFolder,disk.user.folders[folder]);cat(currentFolder,"/");fileView(IN_FOLDER);
    }
    return 1;
}
static void upFolder(void){
    if(fileFilter==IN_FOLDER){
        char folder[130];set(folder,currentFolder);folder[len(folder)-1]=0;
        if(find(folder,"/")){char *last=folder;for(char *s=folder;*s;s++)if(*s=='/')last=s;*last=0;goFolder(folder);}
        else fileView(F_HOME);
    }else fileView(fileFilter==F_HOME||fileFilter>=F_ROOT?F_ROOT:F_HOME);
}
static void openRow(U rowIndex){
    if(rowIndex>=fileCount)return;
    U id=fileRows[rowIndex];
    if(id==HOME_ROW)fileView(F_HOME);
    else if(id==SYSTEM_ROW)fileView(F_SYSTEM);
    else if(id==MEMORY_ROW)fileView(F_MEMORY);
    else if(id>=NFILE)goFolder(disk.user.folders[id-NFILE]);
    else selectRow(rowIndex,1);
}
static void revealFile(U id){
    *currentFolder=0;fileView(ALL_FILES);
    each(i,fileCount)if(disk.files[fileRows[i]].id==id){selectRow(i,0);break;}
}
static void fileHome(void){
    if(fileRow<disk.nfile){
        U wanted=fileRow;const char *path=disk.files[fileRow].name,*base=shortName(path);
        if(base>path){
            char dir[130];write_n(dir,sizeof dir,path,base-path-1);
            if(goFolder(dir)){
                each(i,fileCount)if(fileRows[i]==wanted){selectRow(i,0);break;}
                return;
            }
        }
    }
    fileView(F_HOME);
}
