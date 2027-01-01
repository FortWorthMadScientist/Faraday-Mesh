#include "forge/Gnss.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace forge;
static void sentence(const char* body,char (&out)[160]) {
    unsigned sum=0; for (const char* p=body;*p;++p) sum^=uint8_t(*p);
    snprintf(out,sizeof out,"$%s*%02X",body,sum);
}
int main() {
    char s[160]; Position p; GnssParser g;
    sentence("GNGGA,123519,4807.038,N,01131.000,E,1,08,0.9,100.0,M,0.0,M,,",s);
    assert(validNmea(s)); int q=-1, sats=-1;
    assert(parseGga(s,p,42,q,sats) && p.valid && q==1 && sats==8);
    assert(std::abs(p.lat-48.1173)<0.00001);
    for (const char* c=s;*c;++c) assert(!g.feed(*c,50,p));
    assert(g.feed('\n',50,p) && g.status.sentences==1 && g.status.satellitesUsed==8);
    s[5]^=1; assert(!validNmea(s));
    sentence("GPGGA,123519,,,,,0,00,99.9,,,,,,",s);
    assert(parseGga(s,p,60,q,sats) && !p.valid && q==0 && sats==0);
    sentence("GPGSV,1,1,12",s);
    for (const char* c=s;*c;++c) g.feed(*c,70,p);
    assert(g.feed('\n',70,p) && g.status.satellitesVisible==12);
    sentence("GNRMC,123519,A,4807.038,N,01131.000,E,0,0,010125,,,A",s);
    for (const char* c=s;*c;++c) g.feed(*c,80,p);
    assert(g.feed('\n',80,p) && p.valid);
    g.reset(); assert(!g.status.hasSentence && !g.status.bytes);
    assert(hit(Page::Dashboard,100,160)==Action::Gps);
    puts("GNSS tests passed");
}
