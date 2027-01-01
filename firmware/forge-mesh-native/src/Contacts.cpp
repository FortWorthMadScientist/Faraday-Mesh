#include "forge/Contacts.h"
#include <cstring>
extern "C" {
#include "ed_25519.h"
}
namespace forge {
namespace {
uint32_t read32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
}
int ContactBook::find(const uint8_t key[32]) const {
    if (!key) return -1;
    for (unsigned i=0;i<count;++i) if (!memcmp(items[i].publicKey,key,32)) return int(i);
    return -1;
}
bool ContactBook::remove(const uint8_t key[32]) {
    int i=find(key); if (i<0) return false;
    for (unsigned j=unsigned(i)+1;j<count;++j) items[j-1]=items[j];
    items[--count]={}; return true;
}
int ContactBook::ingest(const uint8_t* p,size_t n,uint32_t now,bool& added) {
    added=false;
    if (!p || n<104 || (p[0]>>6) || ((p[0]>>2)&15)!=4) return -1;
    unsigned route=p[0]&3; size_t pos=(route==0 || route==3)?5:1;
    if (pos>=n) return -1;
    uint8_t path=p[pos++]; size_t pathBytes=size_t((path>>6)+1)*(path&63);
    if (pathBytes>64 || pos+pathBytes+101>=n) return -1;
    pos+=pathBytes;
    const uint8_t* pub=p+pos; const uint8_t* ts=pub+32;
    const uint8_t* sig=ts+4; const uint8_t* app=sig+64;
    size_t appLen=n-(pos+100);
    if (appLen<2 || appLen>32 || !(app[0]&0x80)) return -1;
    uint8_t type=app[0]&15;
    if (type<1 || type>4) return -1;
    uint8_t signedData[68]; memcpy(signedData,pub,36); memcpy(signedData+36,app,appLen);
    if (ed25519_verify(sig,signedData,36+appLen,pub)!=1) return -1;
    size_t off=1; Contact c{}; memcpy(c.publicKey,pub,32); c.type=type;
    if (app[0]&0x10) {
        if (off+8>appLen) return -1;
        c.latitude=int32_t(read32(app+off)); c.longitude=int32_t(read32(app+off+4)); off+=8;
        if (c.latitude < -90000000 || c.latitude>90000000 || c.longitude < -180000000 || c.longitude>180000000) return -1;
    }
    if (app[0]&0x20) off+=2;
    if (app[0]&0x40) off+=2;
    if (off>=appLen) return -1;
    size_t nameLen=appLen-off; if (nameLen>31) return -1;
    for (size_t i=0;i<nameLen;++i) if (app[off+i]<32 || app[off+i]==127) return -1;
    memcpy(c.name,app+off,nameLen); c.advertised=read32(ts);
    if (!c.advertised) return -1;
    int existing=find(pub);
    if (existing>=0 && c.advertised<=items[existing].advertised) return -1;
    if (existing<0 && (!(autoAdd & (1u<<type)) || (maxHops && (path&63)>maxHops))) return -1;
    unsigned index;
    if (existing>=0) index=unsigned(existing);
    else {
        if (count>=MaxContacts) {
            if (!(autoAdd&1)) return -1;
            index=0;
            for (unsigned i=1;i<count;++i) if (items[i].lastModified<items[index].lastModified) index=i;
        } else index=count++;
        added=true;
    }
    c.lastModified=now?now:c.advertised;
    if (existing>=0 && c.lastModified<=items[index].lastModified) c.lastModified=items[index].lastModified+1;
    items[index]=c; return int(index);
}
}
