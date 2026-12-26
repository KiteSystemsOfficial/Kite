// Local word index for saved lessons and retrieval. No model weights.
typedef struct {U count,x[40];} Features;
static int is_stop(const char *w){
    return token("a an the is are was were how whats what tell me my i you do can could please kite your our that about of to for does where when who did it remind remember give show",w);
}
static void features(const char *s,Features *f){
    f->count=0;
    while(*s&&f->count<40){
        if(!word(*s)){s++;continue;}
        char w[72];U n=0;
        while(word(*s)||*s=='\''){if(n<70&&*s!='\'')w[n++]=lower(*s);s++;}
        w[n]=0;
        if(!n||is_stop(w))continue;
        if(eq(w,"favourite")||eq(w,"fav"))set(w,"favorite");
        if(eq(w,"colour"))set(w,"color");
        if(eq(w,"called")||eq(w,"named"))set(w,"name");
        if(eq(w,"pup")||eq(w,"puppy")||eq(w,"doggy"))set(w,"dog");
        if(eq(w,"kitty")||eq(w,"kitten"))set(w,"cat");
        if(eq(w,"bday"))set(w,"birthday");
        if(eq(w,"usually"))continue;
        if(eq(w,"dogs"))set(w,"dog");
        if(eq(w,"cats"))set(w,"cat");
        n=len(w);if(n>4&&w[n-1]=='s'&&w[n-2]!='s')n--;
        U x=fnv(w,n);int exists=0;
        each(i,f->count)if(f->x[i]==x)exists=1;
        if(!exists)f->x[f->count++]=x;
    }
}
static U common(const Features *x,const Features *y){
    U n=0;each(i,x->count)each(j,y->count)if(x->x[i]==y->x[j]){n++;break;}return n;
}
static Features prototypes[NLESSON];
static U docfreq[NLESSON][40],trained;
static void train_personal(void){
    each(i,disk.nlesson)features(lessonAt(i)->q,&prototypes[i]);
    // Count once per unique term per lesson in an open-addressed table.
    // At most 128 x 40 term entries can be active.
    static U keys[8192],count[8192];
    clear(count,sizeof count);
    each(i,disk.nlesson)each(k,prototypes[i].count){
        U id=prototypes[i].x[k],slot=id&8191;
        while(count[slot]&&keys[slot]!=id)slot=(slot+1)&8191;
        keys[slot]=id;count[slot]++;
        docfreq[i][k]=slot;
    }
    each(i,disk.nlesson)each(k,prototypes[i].count)
        docfreq[i][k]=1+count[docfreq[i][k]];
    trained=disk.serial;
}
static int exact(const char *q){
    char a[KTEXT+4],b[KTEXT+4];normalize(q,a,sizeof a);
    each(i,disk.nlesson){
        normalize(lessonAt(i)->q,b,sizeof b);
        if(*a?eq(a,b):eq(q,lessonAt(i)->q))return (int)i;
    }
    return -1;
}
static int retrieve(const char *q){
    int e=exact(q);if(e>=0)return e;
    if(trained!=disk.serial)train_personal();
    Features f;features(q,&f);
    if(!f.count||token(q,"not")||token(q,"never"))return -1;
    U best=0,second=0;int chosen=-1;
    each(i,disk.nlesson){
        Features *p=&prototypes[i];if(!p->count)continue;
        U hit=0,total=0,same=0;
        each(j,p->count){
            U w=40+120/docfreq[i][j];total+=w;
            each(k,f.count)if(p->x[j]==f.x[k]){hit+=w;same++;break;}
        }
        if(!same||(same==1&&(p->count>1||f.count>1)))continue;
        U score=200*hit/(total+hit+100*(f.count-same));
        if(score>best){second=best;best=score;chosen=(int)i;}
        else if(score>second)second=score;
    }
    return best>=78&&best>second+6?chosen:-1;
}
