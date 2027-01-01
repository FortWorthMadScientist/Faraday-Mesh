#include "forge/Companion.h"
#include "forge/Advert.h"
#include "ed_25519.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace forge;
struct Host : CompanionHost {
    ContactBook book; bool manual=false, share=false;
    bool info(CoreInfo& i) override { i.frequencyKhz=910525; i.bandwidthHz=62500; i.sf=7; i.cr=5; i.power=22; return true; }
    bool setName(const char* s) override { return !strcmp(s,"test"); }
    bool setRadio(uint32_t k,uint32_t b,uint8_t s,uint8_t c) override { return k==910525 && b==62500 && s==7 && c==5; }
    bool setPower(int8_t p) override { return p==20; }
    unsigned contactCount() override { return book.count; }
    bool contactAt(unsigned i,Contact& c) override { if(i>=book.count)return false; c=book.items[i]; return true; }
    bool removeContact(const uint8_t* k) override { return book.remove(k); }
    uint8_t autoAdd() override { return book.autoAdd; }
    uint8_t contactHops() override { return book.maxHops; }
    bool setOther(bool m,bool s) override { manual=m; share=s; return true; }
    bool setAutoAdd(uint8_t m,uint8_t h) override { book.autoAdd=m; book.maxHops=h; return true; }
    uint16_t batteryMv() override { return 4100; }
    uint32_t uptime() override { return 42; }
    uint32_t clock() override { return 1700000000; }
    bool setClock(uint32_t t) override { return t>=1700000000; }
    bool advertise(bool) override { return true; }
    bool channel(unsigned,char (&)[RoomNameSize],ChannelKey&) override { return false; }
    bool setChannel(unsigned,const char*,const ChannelKey&) override { return true; }
    bool sendChannel(unsigned,uint32_t,const char*) override { return true; }
    bool popMessage(CompanionFrame&) override { return false; }
};
int main() {
    uint8_t seed[32]{},pub[32],priv[64],pkt[256]; size_t n=0;
    ed25519_create_keypair(pub,priv,seed);
    assert(coreAdvert(pub,priv,"Test",1700000000,true,pkt,sizeof pkt,n));
    ContactBook book; bool added=false;
    assert(book.ingest(pkt,n,1700000001,added)==0 && added && book.count==1);
    assert(!strcmp(book.items[0].name,"Test"));
    assert(book.ingest(pkt,n,1700000002,added)==-1 && !added);
    pkt[40]^=1;
    ContactBook empty; assert(empty.ingest(pkt,n,0,added)==-1);
    pkt[40]^=1; empty.autoAdd=0; assert(empty.ingest(pkt,n,0,added)==-1);
    Host host; host.book=book; CompanionFrame r[2];
    uint8_t start[8]={1}; assert(companionCommand(host,start,8,r)==1 && r[0].bytes[0]==5 && r[0].bytes[56]==7);
    uint8_t query[]={22,3}; companionCommand(host,query,2,r); assert(r[0].bytes[0]==13 && r[0].bytes[2]==16);
    uint8_t contacts[]={4}; companionCommand(host,contacts,1,r); assert(r[0].bytes[0]==2 && r[0].bytes[1]==1);
    auto c=companionContact(book.items[0]); assert(c.len==148 && c.bytes[0]==3 && !memcmp(c.bytes+1,pub,32));
    uint8_t autoadd[]={58,6,3}; companionCommand(host,autoadd,3,r); assert(r[0].bytes[0]==0 && host.book.maxHops==3);
    uint8_t other[]={38,1,0,1,0}; companionCommand(host,other,5,r); assert(r[0].bytes[0]==0 && host.manual && host.share);
    uint8_t unsupported[]={38,1,2,1}; companionCommand(host,unsupported,4,r); assert(r[0].bytes[0]==1);
    uint8_t bad[]={11}; companionCommand(host,bad,1,r); assert(r[0].bytes[0]==1);
    auto msg=companionChannelMessage(1,3,-2.5f,1700000000,"hello"); assert(msg.len==16 && msg.bytes[1]==246 && msg.bytes[5]==3);
    assert(book.remove(pub) && !book.count);
    puts("Companion and contact tests passed");
}
