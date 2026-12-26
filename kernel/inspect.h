#include "digest.h"
static void inspectText(const char *str,char *out,U room){
    U size=len(str),words=0;Byte bytes[32];digest(str,size,bytes);
    each(i,size)if(!white(str[i])&&(!i||white(str[i-1])))words++;
    char hash[65],s[128]="";
    each(i,64)hash[i]="0123456789abcdef"[bytes[i/2]>>((1-i%2)*4)&15];hash[64]=0;
    numcat(s,size);cat(s," bytes   /   ");numcat(s,words);cat(s,words==1?" word":" words");cat(s,"   /   SHA-256\n");cat(s,hash);
    copy(out,room,s);
}
