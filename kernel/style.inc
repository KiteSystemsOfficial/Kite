// Coverage for a circle at one pixel. Only boundary pixels need sampling.
static U cornerMask(U i,U j,U r){
    if(i>=r||j>=r)return 255;
    U a=r-i,b=r-j;
    if(a*a+b*b<=r*r)return 255;
    a--;b--;
    if(a*a+b*b>=r*r)return 0;
    U hits=0;
    for(U v=1;v<16;v+=2)for(U u=1;u<16;u+=2){
        U x=a*16+u,y=b*16+v;
        hits+=x*x+y*y<=256*r*r;
    }
    return (255*hits+32)/64;
}
static void roundRect(U x,U y,U dx,U dy,U radius,U c){
    if(!dx||!dy||dx>w||dy>h)return;
    if(radius*2>dx)radius=dx/2;
    if(radius*2>dy)radius=dy/2;
    U r=radius*density,rgb=colour(c);
    x*=density;y*=density;dx*=density;dy*=density;
    solidPixels(x,y+r,dx,dy-2*r,rgb);
    for(U j=0;j<r;j++){
        U i=0;
        for(;i<r;i++){
            U a=cornerMask(i,j,r);
            if(a==255)break;
            if(!a)continue;
            coverage(x+i,y+j,rgb,a);coverage(x+dx-1-i,y+j,rgb,a);
            coverage(x+i,y+dy-1-j,rgb,a);coverage(x+dx-1-i,y+dy-1-j,rgb,a);
        }
        solidPixels(x+i,y+j,dx-2*i,1,rgb);
        solidPixels(x+i,y+dy-1-j,dx-2*i,1,rgb);
    }
}
static void box(U x,U y,U dx,U dy,U c){roundRect(x,y,dx,dy,dy<=36?9:dy<50?10:12,c);}
static void outline(U x,U y,U dx,U dy,U radius,U stroke,U fill){
    if(dx<3||dy<3)return;
    roundRect(x,y,dx,dy,radius,stroke);
    roundRect(x+1,y+1,dx-2,dy-2,radius-1,fill);
}
static void frameBox(U x,U y,U dx,U dy,U stroke,U fill){
    outline(x,y,dx,dy,dy>90?14:dy>=54?14:dy>=48?12:10,stroke,fill);
}
static void label(U x,U y,const char *s,U color,U base,U size,U max){
    typeset(x,y,s,color,base,size,max*(size==2?21:10));
}
static void txt(U x,U y,const char *s,U c,U base){typeset(x,y,s,c,base,1,w>x?w-x:0);}
static void bold(U x,U y,const char *s,U c,U base,U room){typeset(x,y,s,c,base,3,room);}
static void fine(U x,U y,const char *s,U color,U paper,U widthPx){typeset(x,y,s,color,paper,4,widthPx);}
static void centre(U x,U y,U span,const char *s,U c,U size){
    U n=measureFace(s,~0u,size);
    typeset(x+(n<span?(span-n)/2:0),y,s,c,0,size,span);
}
static void glyphIcon(U x,U y,U type,U c){
    const U ids[]={ICO_TERMINAL,ICO_BROWSER,ICO_MESSAGES,ICO_TERMINAL,ICO_SETTINGS,ICO_FILES,ICO_TEACH,ICO_GRID};
    icon(x,y,ids[type<8?type:7],c);
}
static U toolMark(U kind){
    const U ids[]={ICO_GRID,ICO_TIME,ICO_TASKS,ICO_NOTES,ICO_CALC,ICO_SPARK,ICO_TERMINAL,ICO_TEACH,ICO_GRID};
    return ids[kind<9?kind:0];
}
static void liveDot(U x,U y,U c){
    for(U n=9;n>=5;n--)roundRect(x+4-n,y+4-n,n*2,n*2,n,blend(c,card,4+(9-n)*5));
    roundRect(x,y,8,8,4,c);
}
static void pill(U x,U y,U dx,const char *s,int active){
    U c=active?accent:0x242635,fg=active?0x1b1425:ink;
    if(eq(s,"x")){icon(x+(dx-18)/2,y+9,ICO_CLOSE,muted);return;}
    if(active)roundRect(x,y,dx,36,10,c);
    else outline(x,y,dx,36,10,0x393b4b,c);
    U id=eq(s,"^")?ICO_SEND:eq(s,"+")?ICO_PLUS:eq(s,"<")?ICO_BACK:eq(s,">")?ICO_FORWARD:eq(s,"R")?ICO_REFRESH:ICO_COUNT;
    if(id!=ICO_COUNT){icon(x+(dx-18)/2,y+9,id,fg);return;}
    U size=active?3:7;
    if(prefix(s,"+ ")||prefix(s,"* ")){
        U n=measureFace(s+2,~0u,size)+24;
        if(n+8<=dx){
            U l=x+(dx-n)/2;
            icon(l,y+9,*s=='*'?ICO_STAR:ICO_PLUS,fg);
            typeset(l+24,y+7,s+2,fg,c,size,n-23);
            return;
        }
    }
    if(measureFace(s,~0u,size)+12>dx)size=4;
    centre(x+5,y+7,dx-10,s,fg,size);
}
static U fieldOffset(const char *s,U index,U room,U faceId,U *cursor){
    const Glyph *font=textFaces[0][faceId-1];
    const char *p=s,*end=s;
    U width64=0;
    // Accumulate in the renderer's 1/64 units. Rounding each skipped
    // letter can move the cursor outside a long proportional text field.
    while((U)(end-s)<index&&*end&&*end!='\n')
        width64+=font[uiGlyph(&end)].width64;
    while(p<end&&(width64+32)/64>room)
        width64-=font[uiGlyph(&p)].width64;
    *cursor=(width64+32)/64;
    return p-s;
}
static void inputLine(U x,U y,U dx,const char *s,U index,const char *ph,int focus){
    outline(x,y,dx,44,10,focus?blend(accent,bar,159):0x3a3c4d,card);
    U total=0,offset=fieldOffset(s,index,dx-32,7,&total);
    if(*s)typeset(x+13,y+11,s+offset,ink,card,7,dx-25);
    else typeset(x+13,y+11,ph,soft,card,7,dx-23);
    if(focus)paint(x+12+total,y+12,1,20,accent);
}
static void dialogFrame(U x,U y,U dx,U dy){
    // A short ambient edge over the dimmed parent, without a second framebuffer.
    for(U i=0;i<12;i++){
        U alpha=(12-i)*(12-i)/2;
        for(U v=0;v<density;v++){
            U top=(y+dy+i)*density+v;
            for(U k=18*density;k<(dx-18)*density;k++)
                coverage(x*density+k,top,colour(0x040311),alpha);
        }
    }
    outline(x,y,dx,dy,21,0x404252,0x1b1d2c);
    paint(x+1,y+57,dx-2,1,0x323442);
}
