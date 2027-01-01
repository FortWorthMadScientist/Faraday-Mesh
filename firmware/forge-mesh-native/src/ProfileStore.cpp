#include "forge/Profiles.h"
#ifdef ARDUINO
#include <Preferences.h>
#include <cstring>
namespace forge {
void loadProfiles(Profile (&p)[2]) {
    Preferences n; if (!n.begin("forge-profile",true)) return;
    for (unsigned i=0;i<2;++i) {
        char key[8]; snprintf(key,sizeof key,"p%u",i); Profile v{};
        if (n.getBytesLength(key)==sizeof v && n.getBytes(key,&v,sizeof v)==sizeof v) {
            v.name[31]=0; v.shortName[4]=0;
            if (validProfileName(v.name,31,i==0) && validProfileName(v.shortName,4,false)) p[i]=v;
        }
    }
    n.end();
}
bool saveProfiles(const Profile (&p)[2]) {
    Preferences n; if (!n.begin("forge-profile",false)) return false;
    bool ok=true;
    for (unsigned i=0;i<2;++i) {
        char key[8]; snprintf(key,sizeof key,"p%u",i);
        ok &= n.putBytes(key,&p[i],sizeof p[i])==sizeof p[i];
    }
    n.end(); return ok;
}
}
#endif
