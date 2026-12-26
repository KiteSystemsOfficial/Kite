// Preference IDs are shared with the manual controls. Route both interfaces
// through configure() so range checks, usage data and persistence are identical.
static const char *const names[P_COUNT]={"Appearance","Accent colour","Text size","Clock","Focus length","Automatic tools","Chat starters","Pinned tools","Your name"};
static const char *const options[P_COUNT][4]={
    {"Charcoal","Midnight","Graphite",0},{"Peach","Mint","Lilac","Sky"},
    {"Standard","Large","Small",0},{"12-hour","24-hour",0,0},{0},
    {"Off","On",0,0},{"Off","On",0,0},{0},{0}
};
static void used_pref(U p){
    if(disk.usage[p]<1000000)disk.usage[p]++;
    disk.last[p]=disk.generation+1;
    changed();
}
static int configure(U p,U v){
    if(p>=P_NAME)return 0;
    if(p==P_MIN){if(v<1||v>180)return 0;}
    else if(p==P_PIN){if(v<1||v>4)return 0;}
    else if(v>3||!options[p][v])return 0;
    if(p==P_PIN)disk.pins^=1u<<v;
    else{
        if(disk.prefs[p]==v)return 1;
        disk.prefs[p]=v;
        if(p==P_MIN)focus_min=v;
    }
    used_pref(p);return 1;
}
static int has_any(const char *s,const char *words){
    while(*words){
        char w[48];U n=0;while(*words&&*words!='|'){if(n<47)w[n++]=*words;words++;}
        w[n]=0;if(token(s,w))return 1;
        if(*words)words++;
    }return 0;
}
static void setting_value(U p){
    cat(answer,names[p]);cat(answer," · ");
    if(p==P_PIN){
        if(!disk.pins)cat(answer,"No pins");
        else for(U j=1;j<=4;j++)if(disk.pins&(1u<<j)){cat(answer,tools[j]);cat(answer," ");}
    }else if(p==P_MIN){reply_number(disk.prefs[p]);cat(answer," minutes");}
    else if(p==P_NAME)cat(answer,*disk.name?disk.name:"Not set");
    else cat(answer,options[p][disk.prefs[p]]);
}
static void settings_chat(const char *q){
    tag("Settings");
    int gemma=prefix(event.c,"LLM:");
    U p=P_COUNT,v=~0u;
    char s[KTEXT+4];normalize(q,s,sizeof s);
    int info=prefix(s,"how do i")||prefix(s,"how can i")||prefix(s,"what ")||prefix(s,"show me how")||prefix(s,"where ")||prefix(s,"is my")||prefix(s,"help me")||token(s,"explain");
    if(has_any(s,"do not|dont|never|no change|without changing")){say("I left your settings as they were.");return;}
    if(prefix(q,"call me ")||prefix(q,"my name is ")){if(statement(q))tag("Settings");return;}
    if(gemma&&(info||prefix(s,"why ")||prefix(s,"can you explain ")||prefix(s,"recommend "))){
        tag("Uncertain");say("Ask about a setting or use the manual controls.");return;
    }
    if(token(s,"my name"))p=P_NAME;
    else if(has_any(s,"pin|unpin|dock|bottom bar|menu bar|pinned"))p=P_PIN;
    else if(has_any(s,"accent|mint|peach|lilac|lavender|blue|green|purple|teal|orange|sky"))p=P_ACCENT;
    else if(has_any(s,"font|letter size|text size|larger text|text bigger|text larger|text smaller|bigger text|smaller text|large text|small text"))p=P_SIZE;
    else if(has_any(s,"24h|12h|clock|hour format|military time|24 hour|12 hour|24 hours|12 hours|am pm"))p=P_CLOCK;
    else if(has_any(s,"appearance|background|wallpaper|dusk|charcoal|graphite|midnight|plain|dark mode|dark theme|night mode"))p=P_WALL;
    else if(has_any(s,"temporary shortcuts|automatic shortcuts|temporary apps|temporary tools|automatic tools|automatic apps|auto tools|popups"))p=P_AUTO;
    else if(has_any(s,"starter prompts|suggestions|chat starters|example prompts|quick prompts"))p=P_TIPS;
    else if(has_any(s,"focus|timer|pomodoro"))p=P_MIN;
    if(p==P_COUNT){
        if(has_any(s,"all settings|current settings|my settings|list settings")){
            say("");each(j,P_COUNT){if(j)cat(answer,"\n");setting_value(j);}return;
        }
        if(gemma)tag("Uncertain");
        say("I can change your window colour, accent, text size, clock, timer length, tool suggestions, pins or name. Try “Make the text larger” or “Pin Notes”.");return;
    }
    switch(p){
    case P_WALL:
        if(has_any(s,"graphite|plain|solid|remove|hide|no scenery"))v=2;
        else if(has_any(s,"dark|darker|night|midnight|dim"))v=1;
        else if(has_any(s,"charcoal|dusk|sunset|default|bright|brighter|light|original"))v=0;
        break;
    case P_ACCENT:
        if(has_any(s,"mint|teal|green"))v=1;
        else if(has_any(s,"peach|orange|default|original"))v=0;
        else if(has_any(s,"lilac|purple|lavender"))v=2;
        else if(has_any(s,"sky|blue"))v=3;
        break;
    case P_SIZE:
        if(has_any(s,"standard|normal|reset|default|regular"))v=0;
        else if(has_any(s,"larger|large|bigger|increase|enlarge|easier|too small|up"))v=1;
        else if(has_any(s,"smaller|small|shrink|decrease|tiny|reduce|compact|down"))v=2;
        break;
    case P_CLOCK:
        if(has_any(s,"24|24h|military"))v=1;else if(has_any(s,"12|12h|am pm|am and pm|default"))v=0;
        if(has_any(s,"turn off|disable")&&v<=1)v=!v;
        break;
    case P_MIN:{
        const char *t=s;while(*t&&!digit(*t))t++;
        if(*t)v=number(t);
        if(has_any(s,"reset|original"))v=25;
        break;}
    case P_AUTO:case P_TIPS:
        if(has_any(s,"hide|off|disable|stop|remove|manual|no"))v=0;
        else if(has_any(s,"show|on|enable|allow|yes|automatically"))v=1;
        break;
    case P_PIN:{
        U id=0;for(U j=1;j<=4;j++)if(token(s,tools[j]))id=j;
        if(token(s,"calc"))id=CALC;if(token(s,"timer"))id=FOCUS;
        if(!info&&id){
            int remove=has_any(s,"unpin|remove|hide|take off");
            if(remove==!!(disk.pins&(1u<<id)))configure(P_PIN,id);
            say(tools[id]);cat(answer,remove?" is unpinned.":" is pinned to your bottom bar.");return;
        }break;}
    default:break;
    }
    if(info||v==~0u){
        if(gemma)tag("Uncertain");
        say("");setting_value(p);
        static const char *const tips[]={
            "Choose Charcoal, Midnight or Graphite.","Choose Peach, Mint, Lilac or Sky.",
            "Choose Small, Standard or Large.","Choose a 12-hour or 24-hour clock.",
            "Choose 1 to 180 minutes. A running timer keeps its duration.",
            "Turn automatic tools on or off. You can always open them from Shortcuts.",
            "Choose whether to see examples in an empty Terminal or Chat.",
            "Try “Pin Notes” or “Unpin Focus”.","Type “Call me” followed by your name."};
        cat(answer,"\n");cat(answer,tips[p]);return;
    }
    if(!configure(p,v)){say("Choose a focus length from 1 to 180 minutes.");return;}
    say("Updated · ");setting_value(p);
}
