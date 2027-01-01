#include "forge/Contacts.h"
#ifdef ARDUINO
#include <Preferences.h>
#include <cstring>
namespace forge {
bool loadContacts(ContactBook& book) {
    Preferences p; if (!p.begin("forge-contacts",true)) return false;
    ContactBook b{}; b.autoAdd=p.getUChar("auto",0x1e)&0x1f; b.maxHops=p.getUChar("hops",0);
    unsigned n=p.getUChar("count",0);
    if (n>MaxContacts) { p.end(); return false; }
    for (unsigned i=0;i<n;++i) {
        char key[8]; snprintf(key,sizeof key,"c%u",i);
        if (p.getBytesLength(key)!=sizeof(Contact) || p.getBytes(key,&b.items[i],sizeof(Contact))!=sizeof(Contact)) {
            p.end(); return false;
        }
        b.items[i].name[31]=0;
    }
    b.count=n; book=b; p.end(); return true;
}
bool saveContacts(const ContactBook& b) {
    if (b.count>MaxContacts) return false;
    Preferences p; if (!p.begin("forge-contacts",false)) return false;
    bool ok=true;
    for (unsigned i=0;i<b.count;++i) {
        char key[8]; snprintf(key,sizeof key,"c%u",i);
        ok &= p.putBytes(key,&b.items[i],sizeof(Contact))==sizeof(Contact);
    }
    if (ok) {
        ok &= p.putUChar("auto",b.autoAdd)==1;
        ok &= p.putUChar("hops",b.maxHops)==1;
        ok &= p.putUChar("count",b.count)==1;
    }
    p.end(); return ok;
}
}
#endif
