// User documents live in a bounded namespace on the marked Kite volume.
enum { F_READONLY=1,F_RUN=2,F_BINARY=4 };
static FileDetails *details(U id,int create){
    FileDetails *empty=0;
    each(i,NFILE){
        FileDetails *m=&disk.user.info[i];
        if(m->id==id&&id)return m;
        if(!m->id)empty=m;
    }
    if(!create)return 0;
    if(!empty)each(i,NFILE){
        FileDetails *m=&disk.user.info[i];int found=0;
        each(j,disk.nfile)if(m->id==disk.files[j].id)found=1;
        if(!found){empty=m;break;}
    }
    if(empty){clear(empty,sizeof *empty);empty->id=id;}
    return empty;
}
static U accessMode(U id){FileDetails *m=details(id,0);return m?m->flags:0;}
static void touchFile(U id){
    FileDetails *m=details(id,1);if(m){m->when=++disk.user.access;disk.generation++;}
}
static int folderIndex(const char *path){
    each(i,disk.user.folderCount)if(eq(path,disk.user.folders[i]))return i;
    return -1;
}
static int validPath(const char *path){
    if(!*path||*path=='/'||*path==' '||len(path)>127)return 0;
    const char *start=path;
    for(const char *p=path;;p++){
        if(*p=='/'||!*p){
            U n=p-start;
            if(!n||start[0]==' '||p[-1]==' '||(n==1&&*start=='.')||(n==2&&prefix(start,"..")))return 0;
            if(!*p)return 1;start=p+1;
        }else if((Byte)*p<32||*p=='|'||*p=='\\'||*p==':')return 0;
    }
}
static int parentExists(const char *s){
    char parent[128]="";for(const char *p=s;*p;p++)if(*p=='/')write_n(parent,sizeof parent,s,p-s);
    return !*parent||folderIndex(parent)>=0;
}
static int unusedPath(const char *s){return validPath(s)&&parentExists(s)&&file_index(s)<0&&folderIndex(s)<0;}
static int createFolder(const char *s){
    if(!unusedPath(s)||disk.user.folderCount>=NFOLDER)return 0;
    set(disk.user.folders[disk.user.folderCount],s);disk.user.folderCount++;
    disk.serial++;disk.generation++;return 1;
}
static int removeFolder(const char *path){
    int n=folderIndex(path);if(n<0)return 0;
    char key[130];set(key,path);cat(key,"/");
    each(i,disk.nfile)if(prefix(disk.files[i].name,key))return 0;
    each(i,disk.user.folderCount)if(prefix(disk.user.folders[i],key))return 0;
    U last=--disk.user.folderCount;if(n!=last)set(disk.user.folders[n],disk.user.folders[last]);
    clear(disk.user.folders[last],128);disk.serial++;disk.generation++;return 1;
}
static void initialisePersonal(void){
    if(!disk.user.roomCount){
        disk.user.roomCount=1;disk.user.roomIndex=0;
        set(disk.user.title[0],"First conversation");
        createFolder("Downloads");createFolder("Documents");createFolder("Network");
        disk.generation++;
    }
    if(folderIndex("Trash")<0)createFolder("Trash");
    each(i,disk.nfile)if(!details(disk.files[i].id,0))touchFile(disk.files[i].id);
}
static int editableFile(int i){return i>=0&&!(accessMode(disk.files[i].id)&(F_READONLY|F_BINARY));}
static int safeProgram(int i){
    if(i<0||i>=disk.nfile)return 0;
    Document *d=disk.files+i;U n=len(d->name);
    FileDetails *m=details(d->id,0);
    if(!m||*m->source||(m->flags&F_BINARY)||n<=5||!eq(d->name+n-5,".kite"))return 0;
    const char *s=d->content;
    if(len(s)>198||find(s,"\n")||find(s,"\r")||find(s,";")||find(s,"`"))return 0;
    return prefix(s,"/start ")||prefix(s,"/calc ")||prefix(s,"/task ")||prefix(s,"/note ")||
           eq(s,"/tasks")||eq(s,"/notes")||eq(s,"/files")||eq(s,"/settings")||eq(s,"/stop");
}
static int fileOperation(const char *cmd,const char *a){
    if(prefix(cmd,"/mkdir "))return unusedPath(a)&&disk.user.folderCount<NFOLDER;
    if(prefix(cmd,"/rmdir "))return validPath(a)&&folderIndex(a)>=0;
    if(prefix(cmd,"/run ")){int i=file_index(a);return safeProgram(i)&&(accessMode(disk.files[i].id)&F_RUN);}
    if(prefix(cmd,"/share "))return file_index(a)>=0;
    char name[128];const char *b;
    if(prefix(cmd,"/download ")){
        char link[400];
        return splitFields(a,link,sizeof link,&b)&&prefix(link,"https://")&&webAddress(link)&&unusedPath(b)&&disk.nfile<NFILE;
    }
    if(!splitFields(a,name,sizeof name,&b))return 0;
    int i=file_index(name);
    if(prefix(cmd,"/edit "))return editableFile(i);
    if(prefix(cmd,"/move "))return i>=0&&unusedPath(b)&&!(accessMode(disk.files[i].id)&F_READONLY);
    if(prefix(cmd,"/chmod "))return i>=0&&(eq(b,"read")||eq(b,"write")||
         (eq(b,"run")&&safeProgram(i)));
    return 0;
}
static void reportFiles(char *out,U size,int mode){
    char msg[1024]="";U found=0,bytes=0;
    U rows[NFILE],nr=0;
    each(i,disk.nfile){
        FileDetails *info=details(disk.files[i].id,1);if(!info)continue;
        if(mode==1&&!*info->source)continue;
        if(mode==2){
            U same=0;
            if(!(info->flags&F_BINARY))each(j,i)if(eq(disk.files[j].content,disk.files[i].content))same=1;
            if(!same)continue;
        }
        U k=nr++;
        while(k&&details(disk.files[rows[k-1]].id,1)->when<info->when){rows[k]=rows[k-1];k--;}
        rows[k]=i;
    }
    each(j,nr){
        Document *d=&disk.files[rows[j]];FileDetails *info=details(d->id,1);
        cat(msg,d->name);cat(msg,"   ");if(info->flags&F_READONLY)cat(msg,"read-only  ");
        if(info->flags&F_RUN)cat(msg,"run  ");
        U sz=info->flags&F_BINARY?info->size:len(d->content);bytes+=sz;numcat(msg,sz);cat(msg," B\n");
        if(mode==1){cat(msg,info->source);cat(msg,"\n");}found++;
    }
    if(!found)set(msg,mode==1?"No network files yet.":mode==2?"No matching text copies found.":"No documents yet.");
    if(mode==2&&found)cat(msg,"Similar text. Check each copy before using /delete.");
    copy(out,size,msg);
}
