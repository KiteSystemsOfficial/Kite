// The Files view uses the original Kite layout and native controls.
static U splitFiles,fl,fr,fy,fbottom,fmax,frow,fxFilter,fxReturn,crumbX[12],crumbEnd[12],ncrumb;
static char crumbValue[12][155];
static const char *fileMenus[][11]={
    {0},{"New file","New folder",0},
    {"Recent","All files","Network","Folders","Trash","Check duplicates","Learning history","Help",0},
    {"Attach","Edit text","Rename","Move","Copy","Permissions","Share","Move to Trash","Delete","Run",0}
};
static int canRunDocument(Document *d){
    return d&&(accessMode(d->id)&F_RUN)&&safeProgram(file_index(d->name))&&allowedAction(d->content);
}
static U menuCount(void){
    U n=0;while(fileMenus[fileMenu][n])n++;
    if(fileMenu==3&&!canRunDocument(fileById(filePreview)))n--;
    return n;
}
static U smallWrap(U x,U y,U widthPx,U rows,const char *s,U color,U paper,U omit,int bodyText){
    U n=0,drawn=0;char buf[260];
    while(*s&&drawn<rows){
        U j=0,space=0,size=0;
        while(s[j]&&s[j]!='\n'&&j<255){
            const char *next=s+j;U ch=uiGlyph(&next);
            U advance=textFaces[0][bodyText?5:3][ch].width64;
            if(size+advance>widthPx*64)break;
            size+=advance;if(s[j]==' ')space=j;j=next-s;
        }
        if(space&&s[j]&&s[j]!='\n')j=space;
        while(j&&((Byte)s[j]&192)==128)j--;
        if(!j&&*s!='\n')j=1;
        if(n++>=omit){
            write_n(buf,sizeof buf,s,j);if(y<h)typeset(x,y+drawn*21,buf,color,paper,bodyText?6:4,widthPx);drawn++;
        }
        s+=j;if(*s=='\n'||*s==' ')s++;
    }
    return drawn;
}
static void fileIcon(U x,U y,U id,U c){
    const U ids[]={ICO_FILES,ICO_HOME,ICO_FILE,ICO_DOWNLOAD,ICO_BROWSER,ICO_MORE,
                   ICO_CLOSE,ICO_EDIT,ICO_UP,ICO_REFRESH,ICO_CLIP};
    if(id<11)icon(x,y,ids[id],c);
}
static void displayDate(U t,char *out,U size){
    static const char *const months[]={"","Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    U month=t/100%100,day=t%100;if(!t||month>12||!month||day>31||!day){*out=0;return;}
    char z[26]="";numcat(z,day);cat(z," ");cat(z,months[month]);cat(z," ");numcat(z,t/10000);copy(out,size,z);
}
static void breadcrumbs(void){
    ncrumb=0;
    char here[155];fileAddress(here,sizeof here);
    if(fileFocus==2){inputLine(fl+36,178,fr-fl-44,addressText,len(addressText),"/home",1);return;}
    frameBox(fl,180,fr-fl,40,border,0x191b26);
    fileIcon(fl+13,192,8,muted);fileIcon(fl+43,192,0,muted);
    fxFilter=fr-(w>=1000?122:90);fxReturn=fxFilter-31;
    if(here[0]!='/')typeset(fl+72,189,here,ink,card,3,fxReturn-fl-78);
    else{
        U x=fl+69;const char *s=here;
        while(*s&&ncrumb<12){
            const char *q=(s==here?s+1:find(s,"/"));if(!q)q=s+len(s);
            char name[130];write_n(name,sizeof name,s,q-s);
            U room=measureFace(name,~0u,6)+6;
            if(x+room>fxReturn&&*q){s=skip(q+1);continue;}
            if(ncrumb){icon(x,191,ICO_RIGHT,soft);x+=20;}
            if(x+10>=fxReturn)break;
            if(x+room>fxReturn)room=fxReturn-x;
            typeset(x,189,name,*q?muted:ink,card,6,room);
            crumbX[ncrumb]=x;crumbEnd[ncrumb]=x+room;write_n(crumbValue[ncrumb],155,here,q-here);ncrumb++;x+=room+5;
            if(!*q)break;s=q+(*q=='/');
        }
    }
    fileIcon(fxReturn,192,9,muted);
    frameBox(fxFilter,185,fr-fxFilter-6,30,fileFocus==1?accent:border,card);
    fine(fxFilter+10,189,*filterName?filterName:fileFocus==1?"|":"Filter",fileFocus==1?accent:muted,card,fr-fxFilter-20);
}
static void fileSide(void){
    U x=splitFiles+20,wide=w-x-18,base=fbottom-76;
    paint(splitFiles,56,1,fbottom-56,border);paint(splitFiles,115,w-splitFiles,1,border);
    logo(x+3,77,1);bold(x+32,75,"File chat",ink,bg,104);
    if(wide>249){
        liveDot(w-142,82,e4bReady?0x84e2b5:soft);
        fine(w-127,76,e4bReady?"Gemma 4 E4B":"Gemma offline",muted,bg,114);
    }
    U y=143;
    if(*fileAsk&&*fileReply){
        icon(x+1,y+2,ICO_RIGHT,accent);
        y+=22*smallWrap(x+29,y,wide-32,3,fileAsk,0xf9c5a6,bg,0,1)+24;
    }
    if(*fileReply){
        logo(x,y+2,1);
        U n=smallWrap(x+29,y,wide-32,(base-y-70)/21,fileReply,ink,bg,chatScroll,0);
        U copyY=y+n*21+13;
        fine(x+30,copyY,e4bReady&&*fileAsk&&*fileAsk!='/'?"Gemma 4 E4B":"Kite",0x99e2ce,bg,122);
        icon(x+132,copyY+2,ICO_COPY,muted);fine(x+153,copyY,"Copy",muted,bg,60);
    }else{
        bold(x+6,148,filePreview?"Ask about this file":"Choose a file",ink,bg,wide-8);
        smallWrap(x+6,183,wide-20,4,filePreview?"Ask Gemma about this document or request a summary.":"Select a document to read it or ask Gemma a question. New and Import add files to your own Kite storage.",muted,bg,0,0);
    }
    if(*fileUI||*hint||thinking)fine(x,base-33,*fileUI?fileUI:thinking?progressNote:hint,accent,bg,wide);
    frameBox(x,base,wide,56,fileFocus?border:0x404250,card);
    icon(x+11,base+19,ICO_RIGHT,accent);
    U cursor,offset=fieldOffset(draft,pos,wide-107,6,&cursor);
    if(*draft){
        typeset(x+36,base+16,draft+offset,ink,card,6,wide-95);
        if(!fileFocus)paint(x+36+cursor,base+17,1,20,accent);
    }else typeset(x+36,base+16,"Ask about this file…",soft,card,6,wide-95);
    roundRect(w-65,base+10,36,36,10,0xffab80);fileIcon(w-56,base+19,8,bar);
}
static void filesPage(void){
    splitFiles=w*63/100;fl=w>=1000?30:18;fr=splitFiles-fl;fbottom=h-64;
    U span=fr-fl,available=fbottom-236;
    frow=h>710?43:34;fy=231;
    typeset(fl,80,"Files",ink,bg,5,142);
    frameBox(fr-215,84,78,36,border,card);icon(fr-205,93,ICO_PLUS,ink);typeset(fr-183,91,"New",ink,card,7,43);
    box(fr-130,84,92,36,accent);fileIcon(fr-119,94,3,bar);
    bold(fr-96,91,"Import",bar,accent,58);fileIcon(fr-23,94,5,muted);
    static const char *const places[]={"Root","Home","Documents","Downloads","Network"};
    const U unit[]={0,21,45,80,117,149};
    each(i,5){
        U x=fl+unit[i]*span/149;
        int sel=(!i&&fileFilter==F_ROOT)||(i==1&&fileFilter==F_HOME)||(i==2&&eq(currentFolder,"Documents/"))||(i==3&&eq(currentFolder,"Downloads/"))||(i==4&&fileFilter==NETWORK_FILES);
        U c=sel?accent:muted;
        if(span>530){fileIcon(x+6,143,i,c);x+=25;}
        fine(x+5,140,places[i],c,bg,(unit[i+1]-unit[i])*span/149-(span>530?28:6));
    }
    breadcrumbs();
    Document *d=filePreview?fileById(filePreview):0;
    U ph=d?(available>392?available*47/100:available*44/100):0;
    U end=fbottom-17-ph;
    fmax=(end-fy-36)/frow;if(!fmax)fmax=1;
    if(fileCursor<fileFirst)fileFirst=fileCursor;
    if(fileCursor>=fileFirst+fmax)fileFirst=fileCursor-fmax+1;
    for(U j=fileFirst;j<fileCount&&j<fileFirst+fmax;j++){
        U i=fileRows[j],y=fy+(j-fileFirst)*frow,selected=fileCursor==j;
        U paper=selected?0x232436:bg,fg=selected?accent:ink;
        if(selected)box(fl,y,span,frow-1,paper);
        fileIcon(fl+10,y+frow/2-8,i<NFILE?2:0,fg);
        fine(fl+37,y+frow/2-11,rowName(i),fg,paper,span-(span<515?145:268));
        if(i<NFILE){
            Document *entry=disk.files+i;FileDetails *m=details(entry->id,0);
            U size=m&&(m->flags&F_BINARY)?m->size:len(entry->content);
            char date[32]="",sz[22]="";numcat(sz,size);cat(sz," B");
            FileHistory *hist=historyFor(entry->id,0);if(hist)displayDate(hist->date,date,sizeof date);
            if(span>=515)fine(fr-218,y+frow/2-11,date,muted,paper,110);
            U szWidth=measureFace(sz,~0u,4);
            fine(fr-38-szWidth,y+frow/2-11,sz,muted,paper,szWidth+2);
            fileIcon(fr-25,y+frow/2-8,5,muted);
        }else icon(fr-25,y+frow/2-9,ICO_RIGHT,muted);
    }
    if(!fileCount){
        if(fileFilter==F_SYSTEM){
            smallWrap(fl+8,fy,span-16,7,"Kite Boot    " KITE_BOOT_NAME "\nKite kernel    " KITE_ARCH_NAME "\nGoogle Gemma 4 E4B    read-only model\nFirefox ESR    isolated runtime\n" KITE_LINUX_NAME "    Linux compatibility",ink,bg,0,0);
        }else if(fileFilter==F_MEMORY){
            char info[256]="Learning history   ";numcat(info,historyCount());cat(info," entries\nSaved answers   ");numcat(info,disk.nlesson);
            cat(info,"\nPersonal tools   ");numcat(info,planCount());cat(info,"\nOpen Learning history from the Files menu.");
            smallWrap(fl+8,fy,span-16,6,info,ink,bg,0,0);
        }else fine(fl+8,fy+8,*filterName?"No matching items":"This folder is empty.",soft,bg,span-10);
    }
    char count[60]="";numcat(count,fileCount);cat(count,fileCount==1?" item":" items");
    if(fileFilter!=F_SYSTEM&&fileFilter!=F_MEMORY)fine(fl,end-33,count,soft,bg,span-4);
    if(d){
        U paper=0x161824;
        frameBox(fl,end,span,ph,border,paper);
        fileIcon(fl+16,end+15,2,accent);bold(fl+45,end+12,shortName(d->name),ink,paper,span-275);
        frameBox(fr-211,end+7,87,32,border,card);fileIcon(fr-204,end+15,10,muted);fine(fr-183,end+12,"Attach",ink,card,56);
        fileIcon(fr-110,end+15,7,muted);fileIcon(fr-72,end+15,5,muted);fileIcon(fr-36,end+15,6,muted);
        paint(fl+1,end+46,span-2,1,border);U y=end+59;
        FileDetails *m=details(d->id,0);
        if(m&&*m->source){fine(fl+16,y,m->source,accent,paper,span-30);y+=24;}
        if(ph>y-end+20)smallWrap(fl+16,y,span-33,(ph-(y-end)-6)/21,d->content,0xd4d6e7,paper,fileScroll,1);
    }
    fileSide();
    if(fileMenu){
        U x=fr-205,n=menuCount();frameBox(x,123,205,14+35*n,border,card);
        each(j,n){
            U y=130+j*35;int on=j==menuPick;
            if(on)box(x+6,y,193,34,0x303245);
            fine(x+16,y+5,fileMenus[fileMenu][j],on?accent:ink,on?0x303245:card,177);
        }
    }
}
static void beginFileOp(U menu,U type){
    if(menu==2&&type<6)observeText(H_FILE,fileMenus[2][type],0);
    fileMenu=fileFocus=menuPick=0;*fileUI=0;redraw=1;
    Document *d=fileById(filePreview);
    if(menu==2){
        if(type<4){const U views[]={RECENT_FILES,ALL_FILES,NETWORK_FILES,FOLDERS};fileView(views[type]);return;}
        if(type==4){goFolder("Trash");return;}
        if(type==6){showHistory();return;}
        if(type==5)viewFiles("/clean");
        else set(fileReply,"Choose New to create a document or folder. Open a file to edit, attach or ask Gemma about it.");
        return;
    }
    if(menu==3&&!type&&d){terminalFile=d->id;changeTab(HOME);set(hint,"Attached to Terminal. Choose Actions to detach.");return;}
    if(menu==3&&type==9){
        if(!canRunDocument(d)){set(fileUI,"Check the file and its permissions first.");return;}
        if(*drafts[HOME]||thinking||pendingReview.kind){set(fileUI,"Finish your Terminal conversation first.");return;}
        char cmd[200];set(cmd,d->content);
        char info[400]="Review the action in ";cat(info,d->name);cat(info,"\n");cat(info,cmd);
        changeTab(HOME);
        if(offer(cmd))post("Files",info,"Review");
        return;
    }
    fileDialog(menu,type,d);
}
static void fileClick(U x,U y){
    redraw=1;
    if(fileMenu){
        if(x>=fr-205&&x<fr&&y>=130&&y<130+35*menuCount())beginFileOp(fileMenu,(y-130)/35);
        else fileMenu=0;
        return;
    }
    fileFocus=0;menuPick=0;
    if(x>=splitFiles){
        if(y>=fbottom-76){if(x>=w-70)submit();return;}
        if(*fileReply&&x>=splitFiles+160&&x<=splitFiles+250&&y>=160&&y<fbottom-90){
            set(pasteText,fileReply);set(fileUI,disk.ui.commands?"Copied in Kite. Ctrl+V to paste.":"Copied in Kite.");
        }
        return;
    }
    if(x<fl||x>fr)return;
    if(y>=79&&y<125){
        if(x>=fr-36)fileMenu=2;
        else if(x>=fr-131)beginFileOp(4,0);
        else if(x>=fr-215)fileMenu=1;
        return;
    }
    if(y>=132&&y<169){
        U j=(x-fl)*149/(fr-fl);
        if(j<21)fileView(F_ROOT);else if(j<45)fileView(F_HOME);
        else if(j<80)goFolder("Documents");else if(j<117)goFolder("Downloads");else fileView(NETWORK_FILES);
    }else if(y>=179&&y<224){
        if(x<fl+38){upFolder();return;}
        if(x>=fxFilter){fileFocus=1;return;}
        if(x>=fxReturn){listFiles();return;}
        each(j,ncrumb)if(x>=crumbX[j]&&x<crumbEnd[j]){goFolder(crumbValue[j]);return;}
        fileAddress(addressText,sizeof addressText);fileFocus=2;
    }else if(y>=fy&&y<fy+fmax*frow){
        U row=fileFirst+(y-fy)/frow;
        if(row<fileCount){
            int menu=x>=fr-40&&fileRows[row]<NFILE;
            openRow(row);if(menu)fileMenu=3;
        }
    }else if(filePreview){
        U available=fbottom-236,end=fbottom-17-available*(available>392?47:44)/100;
        if(y>=end&&y<end+47){
            if(x>=fr-47){filePreview=0;*fileReply=*fileAsk=0;}
            else if(x>=fr-85)fileMenu=3;
            else if(x>=fr-120)beginFileOp(3,1);
            else if(x>=fr-214)beginFileOp(3,0);
        }
    }
}
static int fileKeypress(int k){
    if(k>=F1)return 0;
    redraw=1;
    if(fileMenu){
        U n=menuCount();
        if(k==27)fileMenu=0;
        else if(k==UP||k==DOWN)menuPick=(menuPick+(k==UP?n-1:1))%n;
        else if(k==13)beginFileOp(fileMenu,menuPick);
        return 1;
    }
    if(k==12){fileFocus=2;fileAddress(addressText,sizeof addressText);return 1;}
    if(k==6){fileFocus=1;return 1;}
    if(k==14){fileMenu=1;menuPick=0;return 1;}
    if(k==15){fileMenu=2;menuPick=0;return 1;}
    if(fileFocus){
        char *field=fileFocus==1?filterName:addressText;U n=len(field);
        if(k==27){if(fileFocus==1){*filterName=0;listFiles();}fileFocus=0;return 1;}
        if(k==13){if(fileFocus==2)goFolder(addressText);fileFocus=0;return 1;}
        if(k==21)*field=0;
        else if(k==8&&n)field[n-1]=0;
        else if(k>=32&&k<127&&n<126){field[n]=k;field[n+1]=0;}
        if(fileFocus==1)listFiles();
        return 1;
    }
    if(k==27&&!*draft){
        if(*fileUI)*fileUI=0;
        else if(*fileReply)*fileReply=*fileAsk=0;
        else if(*filterName){*filterName=0;listFiles();}
        else if(fileFilter==IN_FOLDER||fileFilter>=F_HOME)upFolder();
        else fileView(F_HOME);
        return 1;
    }
    if(k==8&&!*draft){upFolder();return 1;}
    if((k==UP||k==DOWN)&&fileCount){selectRow((fileCursor+(k==UP?fileCount-1:1))%fileCount,0);return 1;}
    if(k==13&&!*draft&&fileCount){openRow(fileCursor);return 1;}
    if(k==PGUP||k==PGDN){
        U *line=(*fileReply&&!ctrl)?&chatScroll:&fileScroll;
        if(k==PGUP)*line=*line>=4?*line-4:0;else if(*line<3200)*line+=4;
        return 1;
    }
    if(k==13)*fileUI=0;
    return 0;
}
