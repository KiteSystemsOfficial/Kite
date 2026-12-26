// Shared by Kite Boot and the desktop. All layout, input and text metrics
// are in logical units. Only the final coverage is in framebuffer pixels.
#ifndef KITE_RASTER_H
#define KITE_RASTER_H
#include "type.h"
#include "art.h"
static U density=1,screenW,screenH,screenPitch,screenBGR,*screenPixels;
static int dimBehind;
static U uiDensity(U width,U height){return width==2560&&height==1600?2:1;}
static void startRaster(U *pixels,U width,U height,U pitch,U bgr){
    density=uiDensity(width,height);screenW=width;screenH=height;
    screenPixels=pixels;screenPitch=pitch;screenBGR=bgr;dimBehind=0;
}
static U blend(U a,U b,U t){
    U rb=((a&0xff00ff)*t+(b&0xff00ff)*(255-t))+0x800080;
    U g=((a&0xff00)*t+(b&0xff00)*(255-t))+0x8000;
    return (((rb+((rb>>8)&0xff00ff))>>8)&0xff00ff)|(((g+((g>>8)&0xff00))>>8)&0xff00);
}
static U nativePixel(U c){return screenBGR?c:((c&255)<<16)|(c&65280)|(c>>16);}
static U colour(U c){return nativePixel(dimBehind?blend(c,0x060517,114):c);}
static void coverage(U x,U y,U rgb,U alpha){
    if(x>=screenW||y>=screenH||!alpha)return;
    U *out=screenPixels+y*screenPitch+x;
    *out=alpha==255?rgb:blend(rgb,*out,alpha);
}
static void solidPixels(U x,U y,U dx,U dy,U rgb){
    if(x>=screenW||y>=screenH)return;
    if(dx>screenW-x)dx=screenW-x;
    if(dy>screenH-y)dy=screenH-y;
    if(dx*dy>=1500000&&renderRectangle(x,y,dx,dy,rgb,0,0,0))return;
    for(U j=0;j<dy;j++){
        U *dst=screenPixels+(y+j)*screenPitch+x;
        for(U i=0;i<dx;i++)dst[i]=rgb;
    }
}
static void paint(U x,U y,U dx,U dy,U c){
    solidPixels(x*density,y*density,dx*density,dy*density,colour(c));
}
// Use the supplied SVG coverage, including transparency, against the
// actual surface. This also works over selected rows and accent colours.
static void sprite(U x,U y,U dx,U dy,const Byte *src){
    x*=density;y*=density;dx*=density;dy*=density;
    for(U j=0;j<dy;j++)for(U i=0;i<dx;i++,src+=4)
        if(src[3])coverage(x+i,y+j,colour((src[0]<<16)|(src[1]<<8)|src[2]),src[3]);
}
static void icon(U x,U y,U id,U c){
    if(id>=ICO_COUNT)return;
    U d=18*density,rgb=colour(c);
    const Byte *p=(density==2?iconBits2:iconBits1)+id*d*d;
    x*=density;y*=density;
    for(U j=0;j<d;j++)for(U i=0;i<d;i++,p++)if(*p)coverage(x+i,y+j,rgb,*p);
}
static void logo(U x,U y,U scale){
    if(scale>=4)sprite(x,y,94,93,density==2?mascot2:mascot1);
    else if(scale==3)sprite(x,y,46,53,density==2?brand46x2:brand46x1);
    else if(scale==2)sprite(x,y,30,34,density==2?brand30x2:brand30x1);
    else sprite(x,y,18,21,density==2?brand18x2:brand18x1);
}
static U uiGlyph(const char **p){
    const Byte *s=(const Byte*)*p;
    U ch=*s++;
    if(ch<128){*p=(const char*)s;return ch>=32&&ch<127?ch-32:0;}
    U n=ch<192?0:ch<224?1:ch<240?2:3;
    ch&=63>>n;
    while(n&&(*s&192)==128){ch=ch*64+(*s++&63);n--;}
    *p=(const char*)s;
    for(U i=0;punctuation[i];i++)if(punctuation[i]==ch)return 95+i;
    return '?'-32;
}
static U measureFace(const char *s,U count,U size){
    const Glyph *font=textFaces[0][size-1];
    U dx=0;const char *start=s;
    while(*s&&*s!='\n'&&(U)(s-start)<count)dx+=font[uiGlyph(&s)].width64;
    return (dx+32)/64;
}
static U measure(const char *s,U count){return measureFace(s,count,1);}
static U typeset(U x,U y,const char *s,U color,U base,U size,U pixels){
    // Use actual background coverage along glyph edges (including overhangs).
    (void)base;
    if(!size||size>7||x>=screenW/density||y>=screenH/density)return x;
    U pen64=0,rgb=colour(color);
    U room=screenW/density-x;if(pixels>room)pixels=room;
    while(*s&&*s!='\n'){
        U ch=uiGlyph(&s);
        const Glyph *g=textFaces[density-1][size-1]+ch;
        U next=pen64+textFaces[0][size-1][ch].width64;
        if(next>pixels*64+31)break;
        U leftPx=x*density+(pen64*density+32)/64+g->left,topPx=y*density+g->top;
        const Byte *raw=glyphInk+g->offset;
        for(U j=0;j<g->dy;j++)for(U i=0;i<g->dx;i++,raw++)
            if(*raw)coverage(leftPx+i,topPx+j,rgb,*raw);
        pen64=next;
    }
    return x+(pen64+32)/64;
}
#endif
