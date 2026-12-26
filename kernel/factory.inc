// A plan has no system calls. Building and testing it never runs its steps.
// Natural requests use the same compiler as the editable /make format.
static U factoryRequest,previewBuilt;
static Revision previewPlan;
static int compilePlan(const char *s,Revision *r){
    clear(r,sizeof *r);if(len(s)>520||find(s,"\n")||find(s,"\r"))return 0;
    const char *a=find(s,"|");if(!a||a-s>=sizeof r->name)return 0;
    write_n(r->name,sizeof r->name,s,a-s);trim(r->name);
    if(!*r->name||*r->name=='/')return 0;
    while(*a){
        if(r->count>=N_STEP)return 0;
        const char *start=skip(a+1);a=find(start,"|");if(!a)a=start+len(start);
        if(a-start>134)return 0;
        char op[140];write_n(op,sizeof op,start,a-start);trim(op);
        // Gemma may delimit the column list as a separate field.
        // Only accept plain table headings here, never another operation.
        if(eq(op,"table")&&*a){
            const char *fields=skip(a+1);a=find(fields,"|");if(!a)a=fields+len(fields);
            if(a-fields>=89)return 0;
            for(const char *p=fields;p<a;p++)
                if(!word(*p)&&*p!=' '&&*p!=','&&*p!='-'&&*p!='_')return 0;
            set(op,"table ");write_n(op+6,sizeof op-6,fields,a-fields);trim(op);
            if(!find(op,","))return 0;
        }
        Component *c=&r->part[r->count++];
        if(eq(op,"notes"))c->kind=NOTES;
        else if(eq(op,"tasks"))c->kind=TASKS;
        else if(eq(op,"calculator"))c->kind=CALC;
        else if(prefix(op,"focus ")&&digitsOnly(skip(op+6),180)){c->kind=FOCUS;c->target=number(skip(op+6));}
        else if(prefix(op,"file ")){
            int i=file_index(skip(op+5));if(i<0)return 0;
            c->kind=P_DOC;c->target=disk.files[i].id;
        }else if((prefix(op,"calc ")||prefix(op,"table "))&&len(op)<96){
            c->kind=prefix(op,"calc ")?P_FORM:P_TABLE;
            set(c->spec,skip(op+(c->kind==P_FORM?5:6)));
        }else return 0;
    }
    return validateRevision(r);
}
static int factoryPrompt(GPrompt *p,const char *q){
    return gemma_turn(p,G_SYSTEM,"Build a personal tool. Return one plain line only: Title | component | component. Choose one to four components from notes, tasks, focus 25, calculator, calc x*2, table Date,Name,Amount. You may change minutes, arithmetic with input x and column names. No code, URLs, bullets or explanation. Example: Reading log | table Book,Pages | focus 20 | notes")&&gemma_turn(p,G_USER,skip(q+6))&&gemma_turn(p,G_MODEL,0);
}
static void reviewGenerated(Turn *out,const char *s){
    char text[1025];set(text,skip(s));trim(text);previewBuilt=0;
    if(compilePlan(text,&previewPlan)&&freePlan()>=0){
        previewBuilt=1;set(out->a,*out->q?"I can build ":"Based on your recent activity, I suggest ");
        cat(out->a,previewPlan.name);cat(out->a,".");
        each(j,previewPlan.count){
            Component *c=previewPlan.part+j;cat(out->a,"\n");
            if(c->kind==P_TABLE){cat(out->a,"Table with columns   ");cat(out->a,c->spec);}
            else if(c->kind==P_FORM){cat(out->a,"Calculate   ");cat(out->a,c->spec);}
            else if(c->kind==FOCUS){numcat(out->a,c->target);cat(out->a," minute focus timer");}
            else if(c->kind==P_DOC)cat(out->a,"Linked document");
            else if(c->kind<=CALC)cat(out->a,tools[c->kind]);
        }
        set(out->kind,"Tool preview");
    }else{
        set(out->a,"I couldn’t build that design. Try describing a table, a timer or a checklist.");
        set(out->kind,"Kite");
    }
}
