static const char *const operationNames[]={
    "Session","Open the web","Visit website","Visit search result","Download to Files",
    "Get forecast","Prepare a draft","Insert a WhatsApp draft","Use automatic drafting",
    "Read this conversation","Use this page","Remember an excerpt","Forget this memory",
    "Change local data","Clear private history","Test Wi-Fi","Save a link"
};
static void reviewView(void){
    Review *r=&pendingReview;
    U x=(w-640)/2,y=(h-420)/2;
    dialogFrame(x,y,640,420);x+=24;
    logo(x,y+22,1);bold(x+34,y+20,operationNames[r->kind],ink,card,544);
    fine(x,y+60,"Kite security    /    One request only    /    Expires in two minutes",muted,card,585);
    char info[2300]="";
    if(r->kind==RV_DOWNLOAD){set(info,"Save to ");cat(info,r->other);cat(info,"\nHTTPS only. The file will stay inactive.");}
    else if(r->kind==RV_PAGE){set(info,r->parameter==1?"Save readable text to ":r->parameter==2?"Prepare a link to ":"Prepare a download to ");cat(info,r->other);}
    else set(info,r->other);
    cat(info,"\n\n");cat(info,r->value);
    smallWrap(x,y+98,584,11,info,ink,card,reviewScroll,1);
    // Probe one further line outside the viewport. Do not permit hidden text.
    reviewMore=smallWrap(x,h+20,584,1,info,ink,card,reviewScroll+11,1);
    if(reviewScroll)pill(x,y+355,85,"Back",0);
    if(reviewMore)pill(x+96,y+355,100,"More",0);
    pill(x+319,y+355,112,"Cancel",0);
    if(!reviewMore)pill(x+444,y+355,146,r->kind==RV_ERASE?"Erase":"Allow once",1);
}
