// Local graph of deliberately used capabilities. No key logs, pages, chat
// transcripts or file contents enter the graph. A transition expires after
// 20 minutes and never crosses rooms, pauses, or a boot.
#define habits (disk.profile.learning)
static U previousNode,previousRoom,previousTime,noticePlan,skipLearning,wasUpdated;
static Document *fileById(U id){
    each(i,disk.nfile)if(disk.files[i].id==id)return disk.files+i;
    return 0;
}
static int samePart(const Component *a,const Component *b){
    return a->kind==b->kind&&a->target==b->target&&eq(a->spec,b->spec);
}
static int containsPart(const Revision *r,const Component *part){
    each(i,r->count)if(samePart(&r->part[i],part))return 1;
    return 0;
}
static void describePart(const Component *c,char *out,U size){
    char s[160]="";
    if(c->kind==P_PREF&&c->target<P_COUNT)set(s,names[c->target]);
    else if(c->kind==P_DOC||c->kind==P_READER){
        Document *d=fileById(c->target);set(s,d?d->name:"Missing document");
    }else if(c->kind==P_FORM){set(s,"Calculate ");cat(s,c->spec);}
    else if(c->kind==P_TABLE){set(s,c->spec);}
    else if(c->kind<=CALC){
        set(s,tools[c->kind]);
        if(c->kind==FOCUS){cat(s," ");numcat(s,c->target);cat(s," min");}
    }
    copy(out,size,s);
}
// Substitute a literal numeric input. The expression goes exclusively to
// Kite's bounded fixed-point parser, never to a command handler.
static int formula(const char *spec,const char *value,char *out,U room){
    if(!*value||len(value)>18||len(spec)>90)return 0;
    const char *p=value;if(*p=='-'||*p=='+')p++;
    U decimals=0,figures=0;
    while(*p){if(*p=='.')decimals++;else if(!digit(*p))return 0;else figures++;p++;}
    if(decimals>1||!figures)return 0;
    char expressionText[230]="";U hits=0;
    while(*spec){
        char c=*spec++;
        if(lower(c)=='x'){
            if(++hits>4)return 0;
            cat(expressionText,"(");cat(expressionText,value);cat(expressionText,")");
        }else{
            if(!digit(c)&&c!='.'&&c!='+'&&c!='-'&&c!='*'&&c!='/'&&c!='('&&c!=')'&&c!='%'&&c!=' ')return 0;
            char one[]={c,0};cat(expressionText,one);
        }
    }
    return hits&&calculate(expressionText,out,room);
}
static U fieldCount(const char *s){
    if(!*s)return 0;U count=1,chars=0;
    while(*s){
        if(*s==','){if(!chars)return 0;chars=0;count++;}
        else if(!white(*s))chars++;
        s++;
    }
    return chars?count:0;
}
static int validateRevision(const Revision *r){
    if(!*r->name||r->count<1||r->count>N_STEP)return 0;
    U tables=0;
    each(i,r->count){
        const Component *c=&r->part[i];char sample[160]="";
        each(k,i)if(samePart(c,&r->part[k]))return 0;
        switch(c->kind){
        case NOTES:case TASKS:case CALC:break;
        case FOCUS:if(!c->target||c->target>180)return 0;break;
        case P_DOC:case P_READER:if(!fileById(c->target))return 0;break;
        case P_PREF:if(c->target>=P_PIN)return 0;break;
        case P_FORM:if(!formula(c->spec,"1",sample,sizeof sample)||!formula(c->spec,"2",sample,sizeof sample))return 0;break;
        case P_TABLE:if(++tables>1||!fieldCount(c->spec)||fieldCount(c->spec)>5)return 0;break;
        default:return 0;
        }
    }
    return 1;
}
static int freePlan(void){
    each(i,N_PLAN)if(!habits.plan[i].depth)return (int)i;
    return -1;
}
static int publishPlan(U index,const Revision *r){
    if(index>=N_PLAN||!validateRevision(r))return 0;
    Plan *p=habits.plan+index;
    if(p->fixed||p->hidden||p->merged)return 0;
    if(p->depth&&p->versions[0].count==r->count&&eq(p->versions[0].name,r->name)){
        int same=1;each(i,r->count)if(!samePart(&p->versions[0].part[i],&r->part[i]))same=0;
        if(same)return 0;
    }
    wasUpdated=p->depth!=0;
    if(p->depth<N_REV)p->depth++;
    for(U j=p->depth-1;j;j--)p->versions[j]=p->versions[j-1];
    p->versions[0]=*r;p->versions[0].number=++habits.published;
    noticePlan=habits.preferred=index+1;disk.generation++;redraw=1;return 1;
}
static int undoPlan(U index){
    if(index>=N_PLAN)return 0;
    Plan *p=habits.plan+index;
    if(p->depth<2)return 0;
    for(U i=1;i<p->depth;i++)p->versions[i-1]=p->versions[i];
    clear(&p->versions[--p->depth],sizeof(Revision));
    p->fixed=1;
    each(i,N_PLAN)if(habits.plan[i].merged==index+1)habits.plan[i].merged=0;
    noticePlan=0;disk.generation++;return 1;
}
static int matchPlan(const Component *c){
    each(i,N_PLAN){
        Plan *p=habits.plan+i;
        if(!p->manual&&!p->merged&&p->depth&&containsPart(p->versions,c))return i;
    }
    return -1;
}
static void appendPart(Revision *r,const Component *c){
    if(r->count<N_STEP&&!containsPart(r,c))r->part[r->count++]=*c;
}
static void combineActivities(U src,U dest,U weight){
    Component *a=&habits.nodes[src].part,*b=&habits.nodes[dest].part;
    int leftPlan=matchPlan(a),rightPlan=matchPlan(b);
    int index=leftPlan>=0?leftPlan:rightPlan>=0?rightPlan:freePlan();
    if(index<0)return;
    Plan *p=&habits.plan[index];
    if(p->fixed||p->hidden)return;
    int merge=leftPlan>=0&&rightPlan>=0&&leftPlan!=rightPlan;
    if(merge&&(habits.plan[rightPlan].fixed||habits.plan[rightPlan].hidden||habits.plan[rightPlan].entries||habits.plan[leftPlan].entries))return;
    Revision r={0};
    if(p->depth)r=p->versions[0];
    if(!r.count){
        describePart(a,r.name,sizeof r.name);
        if(src!=dest){char item[128];describePart(b,item,sizeof item);cat(r.name," + ");cat(r.name,item);}
    }
    if(r.count&&containsPart(&r,a)&&containsPart(&r,b))return;
    if(merge&&r.count+habits.plan[rightPlan].versions[0].count>N_STEP)return;
    appendPart(&r,a);appendPart(&r,b);
    if(merge){
        Revision *other=habits.plan[rightPlan].versions;
        each(k,other->count)appendPart(&r,&other->part[k]);
    }
    r.evidence=weight;
    if(publishPlan(index,&r)&&merge)habits.plan[rightPlan].merged=index+1;
}
static int activityIndex(const Component *c){
    each(i,N_ACT)if(samePart(&habits.nodes[i].part,c))return i;
    return -1;
}
static void recordUse(const Component *c){
    if(habits.paused||skipLearning||!c->kind)return;
    int index=activityIndex(c);
    if(index<0){
        int oldest=-1;
        each(i,N_ACT){
            Activity *a=&habits.nodes[i];
            if(!a->part.kind){oldest=i;break;}
            if(matchPlan(&a->part)<0&&previousNode!=i+1&&(oldest<0||a->last<habits.nodes[oldest].last))oldest=i;
        }
        if(oldest<0)return;
        index=oldest;
        each(i,N_ACT)habits.edge[index][i]=habits.edge[i][index]=0;
        clear(&habits.nodes[index],sizeof(Activity));habits.nodes[index].part=*c;
    }
    U current=(U)index;
    Activity *node=habits.nodes+current;
    if(node->count<1000000)node->count++;
    node->last=++habits.sequence;
    // Decay link strength to let changing routines outweigh old habits.
    if(!(habits.sequence%256))each(i,N_ACT)each(j,N_ACT)habits.edge[i][j]=habits.edge[i][j]*3/4;
    if(previousNode&&previousRoom==disk.user.roomIndex&&age-previousTime<=1200&&previousNode!=current+1){
        U src=previousNode-1;
        uint16_t *edge=&habits.edge[src][current];
        if(*edge<60000)(*edge)++;
        if(*edge>=3)combineActivities(src,current,*edge);
    }
    previousTime=age;previousNode=current+1;previousRoom=disk.user.roomIndex;
    if(node->part.kind==P_FORM&&node->count>=3&&node->changes>=2)combineActivities(current,current,node->count);
    int related=matchPlan(c);
    if(related>=0&&!habits.plan[related].hidden)habits.preferred=related+1;
    disk.generation++;
}
// Discover ordered, user-defined fields from repeated structured notes.
// Persist the schema. Read the actual values from Notes when the panel
// is opened, so deleting the source note removes it from the view too.
static int structuredNote(const char *line,Component *c,char *values,U cap){
    if(len(line)>235||privateText(line)||find(line,"\n"))return 0;
    *c=(Component){.kind=P_TABLE};*values=0;
    const char *p=line;U fields=0;
    while(*p){
        const char *end=find(p,",");if(!end)end=p+len(p);
        const char *sep=find(p,":");
        if(!sep||sep>=end||sep-p>28||end-sep>54)return 0;
        char name[32],entry[56];write_n(name,sizeof name,p,sep-p);trim(name);
        write_n(entry,sizeof entry,sep+1,end-sep-1);trim(entry);
        if(!*name||!*skip(entry)||len(c->spec)+len(name)+3>=sizeof c->spec)return 0;
        for(const char *k=name;*k;k++)if(!alpha(*k)&&*k!=' ')return 0;
        if(fields){cat(c->spec,", ");add(values,cap,", ");}
        cat(c->spec,name);add(values,cap,skip(entry));fields++;
        p=*end?skip(end+1):end;
    }
    return fields>=2&&fields<=5;
}
static U gatherNotes(const Component *schema,char *values,U capacity){
    U matches=0;const char *p=disk.notes;
    while(*p){
        const char *e=find(p,"\n");if(!e)e=p+len(p);
        char line[240],row[256];Component c;
        if(e-p<236){
            write_n(line,sizeof line,p,e-p);
            if(structuredNote(line,&c,row,sizeof row)&&samePart(schema,&c)){
                add(values,capacity,row);add(values,capacity,"\n");matches++;
            }
        }
        p=*e?e+1:e;
    }
    return matches;
}
static void observeQuick(U type,const char *arg){
    if(habits.paused||skipLearning||!type||type>CALC)return;
    Component c={.kind=type};
    if(type==FOCUS)c.target=focus_min;
    if(type==NOTES&&*arg){
        char scratch[260];Component fields;
        if(structuredNote(arg,&fields,scratch,sizeof scratch)){
            recordUse(&fields);int j=activityIndex(&fields);
            if(j>=0&&habits.nodes[j].count>=3)combineActivities(j,j,habits.nodes[j].count);
            return;
        }
    }
    if(type==CALC&&*arg&&digit(*arg)){
        const char *split=arg;while(digit(*split)||*split=='.')split++;
        char test[160]="",sample[20]="";
        if(*split&&len(split)<88&&split-arg<18){
            set(c.spec,"x");cat(c.spec,split);write_n(sample,sizeof sample,arg,split-arg);
            if(formula(c.spec,"1",test,sizeof test)&&formula(c.spec,"2",test,sizeof test)&&formula(c.spec,sample,test,sizeof test)){
                c.kind=P_FORM;
                int i=activityIndex(&c);
                if(i>=0&&!eq(habits.nodes[i].sample,sample))habits.nodes[i].changes++;
                recordUse(&c);i=activityIndex(&c);if(i>=0)set(habits.nodes[i].sample,sample);
                return;
            }
            *c.spec=0;
        }
    }
    recordUse(&c);
}
static void observeReference(U id,U kind){
    Component c={.kind=kind,.target=id};recordUse(&c);
}
static void favourComponent(U index,U selected){
    if(index>=N_PLAN||habits.paused)return;
    Plan *p=habits.plan+index;
    if(!p->depth||p->fixed||p->manual||selected>=p->versions[0].count)return;
    Revision r=p->versions[0];int node=activityIndex(r.part+selected);
    if(node<0)return;
    Activity *a=&habits.nodes[node];if(a->uses<1000000)a->uses++;
    if(selected&&a->uses>=4){
        int before=activityIndex(r.part);if(before>=0&&a->uses>=habits.nodes[before].uses+4){
            Component x=r.part[selected];while(selected){r.part[selected]=r.part[selected-1];selected--;}
            r.part[0]=x;r.evidence=a->uses;publishPlan(index,&r);
        }
    }
    disk.generation++;
}
static U planCount(void){
    U n=0;each(i,N_PLAN){Plan *p=habits.plan+i;if(p->depth&&!p->hidden&&!p->merged)n++;}return n;
}
static void forgetPatterns(void){
    clear(habits.nodes,sizeof habits.nodes);clear(habits.edge,sizeof habits.edge);
    each(i,N_PLAN){
        Plan *p=habits.plan+i;
        if(p->manual||p->entries){p->merged=0;continue;}
        each(k,NQUICK)if(disk.shortcuts[k].type==8&&number(disk.shortcuts[k].arg)==i+1)unlist(k+1);
        clear(p,sizeof *p);
    }
    previousNode=noticePlan=habits.preferred=habits.sequence=0;
    disk.generation++;
}
