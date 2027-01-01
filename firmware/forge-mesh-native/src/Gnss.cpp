#include "forge/Gnss.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>
namespace forge {
namespace {
int nibble(char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='A' && c<='F') return c-'A'+10;
    if (c>='a' && c<='f') return c-'a'+10;
    return -1;
}
bool number(const char* s,int& v) {
    if (!s || !*s || strlen(s)>3) return false;
    v=0; for (;*s;++s) { if (*s<'0' || *s>'9') return false; v=v*10+*s-'0'; } return true;
}
bool coord(const char* s,const char* h,bool lat,double& v) {
    if (!s || !*s || !h || strlen(h)!=1) return false;
    char* end=nullptr; double raw=strtod(s,&end);
    if (*end || !(raw>=0 && raw<=18000)) return false;
    int deg=int(raw/100); double min=raw-deg*100;
    int max=lat?90:180;
    if (deg>max || min>=60 || (deg==max && min!=0)) return false;
    if (lat ? (*h!='N' && *h!='S') : (*h!='E' && *h!='W')) return false;
    v=deg+min/60; if (*h=='S' || *h=='W') v=-v;
    return true;
}
size_t fields(const char* line,char (&buf)[160],char* (&f)[10]) {
    const char* star=strchr(line,'*'); if (!star || star-line>=160) return 0;
    size_t n=size_t(star-line-1); memcpy(buf,line+1,n); buf[n]=0;
    size_t count=0; char* p=buf;
    while (p && count<10) { f[count++]=p; char* comma=strchr(p,','); if (comma) { *comma=0; p=comma+1; } else p=nullptr; }
    return count;
}
}
bool validNmea(const char* line) {
    if (!line || *line!='$') return false;
    const char* star=strchr(line,'*');
    if (!star || star-line<6 || star-line>150 || !star[1] || !star[2] || star[3]) return false;
    int a=nibble(star[1]), b=nibble(star[2]); if (a<0 || b<0) return false;
    unsigned sum=0; for (const char* p=line+1;p<star;++p) sum^=uint8_t(*p);
    return sum==unsigned(a*16+b);
}
bool parseGga(const char* line,Position& pos,uint32_t now,int& quality,int& sats) {
    if (!validNmea(line)) return false;
    char buf[160],*f[10]; size_t n=fields(line,buf,f);
    if (n<8 || strlen(f[0])!=5 || strcmp(f[0]+2,"GGA")) return false;
    int q,s; if (!number(f[6],q) || !number(f[7],s) || q>8 || s>99) return false;
    quality=q; sats=s;
    if (!q) { pos.valid=false; return true; }
    double lat,lon;
    if (!coord(f[2],f[3],true,lat) || !coord(f[4],f[5],false,lon)) return false;
    pos={lat,lon,now,true}; return true;
}
void GnssParser::reset() { used=0; line[0]=0; status=GnssStatus(); }
bool GnssParser::feed(char c,uint32_t now,Position& position) {
    ++status.bytes;
    if (c=='$') { used=0; line[used++]=c; return false; }
    if (!used || c=='\r') return false;
    if (c!='\n') {
        if (used>=sizeof(line)-1 || uint8_t(c)<32 || uint8_t(c)>126) { used=0; return false; }
        line[used++]=c; return false;
    }
    line[used]=0; used=0;
    if (!validNmea(line)) return false;
    status.hasSentence=true; status.lastSentence=now; ++status.sentences;
    memcpy(status.lastType,line+1,5); status.lastType[5]=0;
    if (!strncmp(line+3,"GGA",3)) parseGga(line,position,now,status.fixQuality,status.satellitesUsed);
    else if (!strncmp(line+3,"RMC",3)) parseRmc(line,position,now);
    else if (!strncmp(line+3,"GSV",3)) {
        char buf[160],*f[10]; size_t n=fields(line,buf,f); int count;
        if (n>=4 && number(f[3],count) && count<=99) status.satellitesVisible=count;
    }
    return true;
}
}
