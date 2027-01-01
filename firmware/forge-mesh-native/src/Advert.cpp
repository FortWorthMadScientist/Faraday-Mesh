#include "forge/Advert.h"
#include <cstring>
#include <cstdio>
extern "C" {
#include "ed_25519.h"
}
#ifdef ARDUINO
#include <Preferences.h>
#include <esp_system.h>
#endif
namespace forge {
bool coreAdvert(const uint8_t pub[32], const uint8_t priv[64], const char* name,
                uint32_t timestamp, bool flood, uint8_t* out, size_t cap, size_t& len, const Position* position) {
    len = 0;
    if (!pub || !priv || !name || !out || !timestamp) return false;
    size_t n = strlen(name);
    if (!n || n > 31) return false;
    bool loc=position && position->valid && position->lat>=-90 && position->lat<=90 &&
             position->lon>=-180 && position->lon<=180;
    if (loc && n>23) n=23;
    size_t extra=loc?8:0;
    if (cap<103+n+extra) return false;
    // MeshCore advert: public key, timestamp, signature and chat-node app data.
    out[0] = flood ? 0x11 : 0x12; out[1] = 0;
    memcpy(out + 2, pub, 32);
    for (unsigned i = 0; i < 4; ++i) out[34+i] = uint8_t(timestamp >> (8*i));
    out[102]=loc?0x91:0x81;
    if (loc) {
        int32_t lat=int32_t(position->lat*1000000), lon=int32_t(position->lon*1000000);
        for (unsigned i=0;i<4;++i) { out[103+i]=uint8_t(uint32_t(lat)>>(8*i)); out[107+i]=uint8_t(uint32_t(lon)>>(8*i)); }
    }
    memcpy(out+103+extra,name,n);
    uint8_t signedData[80]{}; memcpy(signedData,out+2,36);
    memcpy(signedData+36,out+102,n+1+extra);
    ed25519_sign(out+38,signedData,37+n+extra,pub,priv);
    len=103+n+extra; return true;
}
#ifdef ARDUINO
bool loadIdentity(uint8_t pub[32], uint8_t priv[64]) {
    Preferences p;
    if (!p.begin("forge-id", false)) return false;
    bool ok = p.getBytesLength("pub") == 32 && p.getBytesLength("priv") == 64 &&
              p.getBytes("pub", pub, 32) == 32 && p.getBytes("priv", priv, 64) == 64;
    if (!ok) {
        uint8_t seed[32]; esp_fill_random(seed, sizeof seed);
        ed25519_create_keypair(pub, priv, seed);
        memset(seed, 0, sizeof seed);
        ok = p.putBytes("pub", pub, 32) == 32 && p.putBytes("priv", priv, 64) == 64;
    }
    p.end(); return ok;
}
#endif
}
