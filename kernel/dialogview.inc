static U dialogX,dialogY,dialogW;
// One list drives row labels, icons, mouse bounds and each action.
enum { A_FOCUS,A_TASKS,A_NOTES,A_CALC,A_DESIGN,A_PERSONALISE,A_HISTORY,A_SYSTEM,A_DETACH };
static const struct { const char *name; U icon; } actionList[]={
    {"Set a focus timer",ICO_TIME},{"Manage tasks",ICO_TASKS},{"Write a note",ICO_NOTES},
    {"Open calculator",ICO_CALC},{"Design a tool",ICO_GRID},{"Suggest a personal tool",ICO_SPARK},
    {"View learning history",ICO_MEMORY},{"View system details",ICO_TERMINAL},{"Detach file",ICO_FILES}
};
enum { ACTION_W=388,ACTION_TOP=61,ACTION_STEP=45,ACTION_ROW=39 };
static U actionCount(void){return A_DETACH+(doc()!=0);}
static void actionsView(void){
    U height=ACTION_TOP+actionCount()*ACTION_STEP+13;
    U x=dialogX=(w-ACTION_W)/2,y=dialogY=(h-height)/2;
    dialogW=ACTION_W;
    dialogFrame(x,y,ACTION_W,height);
    logo(x+20,y+20,1);bold(x+54,y+18,"Actions",ink,card,200);
    pill(x+ACTION_W-54,y+10,36,"x",0);
    each(i,actionCount()){
        U top=y+ACTION_TOP+i*ACTION_STEP;
        outline(x+15,top,ACTION_W-30,ACTION_ROW,10,0x393b4b,0x242635);
        icon(x+28,top+10,actionList[i].icon,accent);
        typeset(x+60,top+8,actionList[i].name,ink,0x242635,7,ACTION_W-118);
        icon(x+ACTION_W-47,top+10,ICO_GO,soft);
    }
}
#include "connection_view.inc"
static void formView(void){
    if(form.type==D_ACTIONS){actionsView();return;}
    U x=dialogX=(w-636)/2,y=dialogY=(h-382)/2,dx=dialogW=636;
    dialogFrame(x,y,dx,382);x+=24;dx-=48;
    logo(x,y+20,1);bold(x+32,y+18,form.title,ink,card,dx-78);pill(x+dx-36,y+10,36,"x",0);
    if(form.type==D_WIRELESS||form.type==D_NETWORKS||form.type==D_JOIN){connectionView(x,y,dx);return;}
    if(form.type==D_PREF||form.type==D_SHORTCUT){
        U n=form.type==D_PREF?3:7;
        typeset(x,y+87,"Choose a spot to keep this favourite in place.",ink,card,6,dx);
        each(j,n){
            char t[]="1";t[0]+=j;
            U active=n==7?disk.places[j]==form.item:disk.top[j]==form.item;
            pill(x+78*j,y+154,66,t,active);
        }
        pill(x,y+236,156,"Release spot",0);
    }else if(form.type==D_HISTORY_EDIT){
        smallWrap(x,y+69,dx,4,form.text[1],ink,card,0,0);
        fine(x,y+172,"Answer to remember",muted,card,dx-100);
        pill(x+dx-88,y+163,88,"Clear",0);
        inputLine(x,y+208,dx,form.text[0],form.at[0],"Type the corrected answer",1);
    }else if(form.type==D_CLEAR_LEARNING){
        bold(x,y+86,"Clear activity and pause personalisation?",ink,card,dx);
        smallWrap(x,y+136,dx,5,"This clears activity, search suggestions, patterns and automatic tools without saved records. Saved answers stay in Learning history. Choose Forget on an answer to remove it. Your chats and files stay on this computer.",muted,card,0,0);
    }else if(form.type==D_COMMANDS){
        bold(x,y+95,disk.ui.commands?"Use the graphical interface only?":"Add command input to the graphical interface?",ink,card,dx);
        smallWrap(x,y+157,dx,4,"You can always use the buttons and talk to Gemma. Command input adds typed instructions to Terminal. It doesn’t change access to your computer.",muted,card,0,0);
    }else{
        if(*form.path)fine(x,y+63,form.path,accent,card,dx);
        each(i,form.count){
            U t=y+93+93*i;fine(x,t,form.labels[i],muted,card,dx);
            if(form.type==D_FILE&&form.menu==3&&form.item==5){
                const char *value[]={"read","write","run"};
                each(j,3)pill(x+j*190,t+32,180,j==0?"Read only":j==1?"Editable":"Allow run",eq(form.text[0],value[j]));
            }else inputLine(x,t+26,dx,form.text[i],form.at[i],i?"":"",form.field==i);
        }
        if(form.type==D_BUILD)smallWrap(x,y+210,dx,2,"Describe a tool you would use regularly, such as a reading log with a timer.",muted,card,0,0);
    }
    fine(x,y+271,form.issue,accent,card,dx);
    pill(x+dx-297,y+317,100,"Cancel",0);
    if(*form.button)pill(x+dx-185,y+317,185,form.button,1);
}
static void reviewPageAction(void){
    if(!pageProposal||!identicalURL(currentLink,pageURL)){clearPageAction();set(webIssue,"Ask again on this page.");return;}
    if(pageProposal==PAGE_TEXT||pageProposal==PAGE_DOWNLOAD){
        int download=pageProposal==PAGE_DOWNLOAD;
        startDialog(D_SAVE,download?"Download this page":"Save page text","Save in Kite Files as","",download?"Download":"Save");
        form.item=download;fillForm(0,download?"Downloads/page.html":"Downloads/page.txt");return;
    }
    if(pageProposal==PAGE_SHARE||pageProposal==PAGE_COPY){
        U op=pageProposal;clearPageAction();
        if(op==PAGE_SHARE)sharePage();else copyPageLink();
        return;
    }
    startDialog(D_PAGE_REVIEW,pageProposal==PAGE_TASK?"Add a task":pageProposal==PAGE_NOTE?"Add to Notes":"Search DuckDuckGo",
        pageProposal==PAGE_SEARCH?"Search terms":"Review the text","","Confirm");
    form.item=pageProposal;fillForm(0,pageValue);
}
static void actionPick(U i){
    if(i>=actionCount())return;
    closeDialog();
    if(i<=A_CALC){
        // A deliberate click must work even when automatic popups are off.
        const U types[]={FOCUS,TASKS,NOTES,CALC};char value[12]="";
        if(i==A_FOCUS)numcat(value,disk.prefs[P_MIN]);
        byId("quick",getKey(types[i],value),0);
    }
    else if(i==A_DESIGN)designDialog();
    else if(i==A_PERSONALISE)personalise();
    else if(i==A_HISTORY)showLibrary(1);
    else if(i==A_SYSTEM)systemInfo("System details");
    else if(i==A_DETACH&&doc()){attachment=terminalFile=0;set(hint,"File detached.");}
}
static void formClick(U mx0,U my0){
    redraw=1;
    if(form.type==D_ACTIONS){
        U x=mx0-dialogX,y=my0-dialogY;
        if(x>=ACTION_W-54&&x<ACTION_W-18&&y>=10&&y<46){closeDialog();return;}
        if(x>=15&&x<ACTION_W-15&&y>=ACTION_TOP&&(y-ACTION_TOP)%ACTION_STEP<ACTION_ROW)
            actionPick((y-ACTION_TOP)/ACTION_STEP);
        return;
    }
    U x=mx0-dialogX-24,y=my0-dialogY;
    if(x>=552&&x<588&&y>=10&&y<50){closeDialog();return;}
    if(x>=588||y>=382)return;
    if(form.type==D_WIRELESS||form.type==D_NETWORKS||form.type==D_JOIN){connectionClick(x,y);return;}
    if(form.type==D_SHORTCUT||form.type==D_PREF){
        int quick=form.type==D_SHORTCUT;
        int dest=-2;
        if(y>=154&&y<190&&x%78<66&&x/78<(quick?7:3))dest=x/78;
        if(y>=236&&y<272&&x<156)dest=-1;
        if(dest>=-1){
            if(dest>=0&&(quick?disk.protect[dest]&&disk.places[dest]!=form.item:disk.fixed[dest]&&disk.top[dest]!=form.item)){
                set(form.issue,"Release the favourite in that spot first.");return;
            }
            byId(quick?"star":"favourite",form.item,dest);closeDialog();return;
        }
    }
    U start=form.type==D_HISTORY_EDIT?208:119;
    if(form.type==D_HISTORY_EDIT&&y>=163&&y<199&&x>=500&&x<588){
        fillForm(0,"");*form.issue=0;return;
    }
    each(i,form.count)if(y>=start+93*i&&y<start+47+93*i){
        form.field=i;
        if(form.type==D_FILE&&form.menu==3&&form.item==5)fillForm(0,x<190?"read":x<380?"write":"run");
        else{
            U first=fieldOffset(form.text[i],form.at[i],556,6,&form.offset);
            U k=first;while(form.text[i][k]&&measureFace(form.text[i]+first,k-first+1,6)+9<x)k++;
            form.at[i]=k;
        }
        return;
    }
    if(y>=317&&y<353){
        if(x>=403&&*form.button)confirmForm();
        else if(x>=291&&x<391){if(form.type==D_COMMANDS&&!disk.ui.commands&&suggestCommands)commandChoice(0);else closeDialog();}
    }
}
