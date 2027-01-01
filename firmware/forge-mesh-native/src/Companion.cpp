#include "forge/Companion.h"
#include <cstring>
#include <cmath>
namespace forge {
namespace {
uint32_t read32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
void put32(uint8_t* p, uint32_t v) { for (unsigned i=0; i<4; ++i) p[i] = uint8_t(v >> (8*i)); }
unsigned error(CompanionFrame& r, uint8_t e) { r = {}; r.len=2; r.bytes[0]=1; r.bytes[1]=e; return 1; }
unsigned okay(CompanionFrame& r) { r = {}; r.len=1; return 1; }
}
unsigned companionCommand(CompanionHost& host, const uint8_t* p, size_t n, CompanionFrame (&r)[2]) {
    r[0] = {}; r[1] = {};
    if (!p || !n || n > CompanionMaxFrame) return error(r[0],6);
    CoreInfo info;
    switch (p[0]) {
    case 1: { // APP_START
        if (n < 8 || !host.info(info)) return error(r[0],6);
        auto& b=r[0].bytes; b[0]=5; b[1]=1; b[2]=info.power; b[3]=info.maxPower;
        memcpy(b+4,info.publicKey,32); put32(b+36,uint32_t(info.latitude)); put32(b+40,uint32_t(info.longitude));
        b[45]=info.locationPolicy; b[47]=info.manualContacts; // remaining optional flags default to disabled
        put32(b+48,info.frequencyKhz); put32(b+52,info.bandwidthHz); b[56]=info.sf; b[57]=info.cr;
        size_t l=strlen(info.name); memcpy(b+58,info.name,l); r[0].len=58+l; return 1;
    }
    case 22: { // DEVICE_QUERY
        if (n < 2) return error(r[0],6);
        auto& b=r[0].bytes; b[0]=13; b[1]=3; b[2]=MaxContacts/2; b[3]=MaxRooms;
        // PIN is intentionally not disclosed over the connection.
        memcpy(b+8,"Forge",5); memcpy(b+20,"Forge Mesh T-Deck",17);
        memcpy(b+60,"Rev10",5); r[0].len=82; return 1;
    }
    case 4: // BLE transport streams contacts after this header.
        r[0].len=5; r[0].bytes[0]=2; put32(r[0].bytes+1,host.contactCount()); return 1;
    case 15:
        if (n<33) return error(r[0],6);
        return host.removeContact(p+1) ? okay(r[0]) : error(r[0],2);
    case 30: {
        if (n<33) return error(r[0],6);
        for (unsigned i=0;i<host.contactCount();++i) {
            Contact c{};
            if (host.contactAt(i,c) && !memcmp(c.publicKey,p+1,32)) { r[0]=companionContact(c); return 1; }
        }
        return error(r[0],2);
    }
    case 38:
        if (n<2 || p[1]>1 || (n>=3 && p[2]!=0) || (n>=4 && p[3]>1) || (n>=5 && p[4]!=0)) return error(r[0],1);
        if (!host.info(info)) return error(r[0],4);
        return host.setOther(p[1]!=0,n>=4?p[3]!=0:info.locationPolicy!=0) ? okay(r[0]) : error(r[0],4);
    case 58:
        if (n<2 || (p[1]&~0x1f) || (n>=3 && p[2]>64)) return error(r[0],6);
        return host.setAutoAdd(p[1],n>=3?p[2]:host.contactHops()) ? okay(r[0]) : error(r[0],4);
    case 59:
        r[0].len=3; r[0].bytes[0]=25; r[0].bytes[1]=host.autoAdd(); r[0].bytes[2]=host.contactHops(); return 1;
    case 56:
        if (n<2 || p[1]!=0) return error(r[0],1);
        r[0].len=11; r[0].bytes[0]=24; r[0].bytes[1]=0;
        { uint16_t mv=host.batteryMv(); r[0].bytes[2]=uint8_t(mv); r[0].bytes[3]=uint8_t(mv>>8); }
        put32(r[0].bytes+4,host.uptime()); return 1;
    case 5:
        r[0].len=5; r[0].bytes[0]=9; put32(r[0].bytes+1,host.clock()); return 1;
    case 6:
        if (n < 5) return error(r[0],6);
        return host.setClock(read32(p+1)) ? okay(r[0]) : error(r[0],6);
    case 7:
        if (n < 2) return error(r[0],6);
        return host.advertise(p[1] == 1) ? okay(r[0]) : error(r[0],4);
    case 8: {
        if (n < 2 || n > 32 || memchr(p+1,0,n-1)) return error(r[0],6);
        char name[32]{}; memcpy(name,p+1,n-1);
        return host.setName(name) ? okay(r[0]) : error(r[0],6);
    }
    case 10:
        if (host.popMessage(r[0])) return 1;
        r[0].len=1; r[0].bytes[0]=10; return 1;
    case 11:
        if (n < 11 || (n>=12 && p[11]!=0)) return error(r[0],6);
        return host.setRadio(read32(p+1),read32(p+5),p[9],p[10]) ? okay(r[0]) : error(r[0],6);
    case 12:
        if (n < 2) return error(r[0],6);
        return host.setPower(int8_t(p[1])) ? okay(r[0]) : error(r[0],6);
    case 20: {
        r[0].len=11; r[0].bytes[0]=12;
        uint16_t mv=host.batteryMv(); r[0].bytes[1]=uint8_t(mv); r[0].bytes[2]=uint8_t(mv>>8);
        // Storage capacity is unknown and reported as zero.
        return 1;
    }
    case 31: {
        if (n < 2 || p[1] >= MaxRooms) return error(r[0],2);
        char name[RoomNameSize]{}; ChannelKey key{};
        if (!host.channel(p[1],name,key)) return error(r[0],2);
        auto& b=r[0].bytes; b[0]=18; b[1]=p[1]; memcpy(b+2,name,32);
        if (key.len == 16) memcpy(b+34,key.bytes,16);
        r[0].len=50; return 1;
    }
    case 32: {
        if (n < 50 || p[1] >= MaxRooms) return error(r[0],6);
        char name[RoomNameSize]{}; memcpy(name,p+2,31);
        ChannelKey key{}; key.len=16; memcpy(key.bytes,p+34,16);
        return host.setChannel(p[1],name,key) ? okay(r[0]) : error(r[0],6);
    }
    case 3: {
        if (n < 8 || p[1] != 0 || p[2] >= MaxRooms || n-7 > 150 || memchr(p+7,0,n-7))
            return error(r[0],6);
        char msg[151]{}; memcpy(msg,p+7,n-7);
        return host.sendChannel(p[2],read32(p+3),msg) ? okay(r[0]) : error(r[0],4);
    }
    default: return error(r[0],1); // Never silently accept unimplemented operations.
    }
}
CompanionFrame companionContact(const Contact& c,uint8_t code) {
    CompanionFrame r{}; auto* b=r.bytes;
    b[0]=code; memcpy(b+1,c.publicKey,32); b[33]=c.type; b[34]=c.flags; b[35]=0xff;
    memcpy(b+100,c.name,32); put32(b+132,c.advertised);
    put32(b+136,uint32_t(c.latitude)); put32(b+140,uint32_t(c.longitude));
    put32(b+144,c.lastModified); r.len=148; return r;
}
CompanionFrame companionChannelMessage(unsigned channel, uint8_t path, float snr,
                                      uint32_t timestamp, const char* text) {
    CompanionFrame r{};
    if (channel >= MaxRooms || !text) return r;
    size_t n=strlen(text); if (n > CompanionMaxFrame-11) n=CompanionMaxFrame-11;
    int scaled=std::isfinite(snr) ? int(snr*4) : 0;
    if (scaled < -128) scaled=-128;
    if (scaled > 127) scaled=127;
    r.bytes[0]=17; r.bytes[1]=uint8_t(int8_t(scaled)); r.bytes[4]=channel;
    r.bytes[5]=path; r.bytes[6]=0; put32(r.bytes+7,timestamp);
    memcpy(r.bytes+11,text,n); r.len=11+n; return r;
}
}
