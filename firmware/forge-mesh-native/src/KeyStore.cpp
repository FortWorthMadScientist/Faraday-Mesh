#include "forge/Protocol.h"
#include <Preferences.h>
#include <cstring>
#include <cstdio>
namespace forge {
namespace {
struct Record { char name[32]; ChannelKey key; };
void makeKey(Network n, const char* room, char (&out)[12]) {
    uint32_t h = 2166136261u;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(room); *p; ++p) h = (h ^ *p) * 16777619u;
    snprintf(out, sizeof out, "k%u%08lx", index(n), (unsigned long)h);
}
}
bool loadKey(Network n, const char* room, ChannelKey& key) {
    key = {};
    char k[12]; makeKey(n, room, k); Preferences p;
    if (!p.begin("forge-keys", true)) return false;
    Record r{};
    bool ok = p.getBytesLength(k) == sizeof r && p.getBytes(k, &r, sizeof r) == sizeof r &&
              !strncmp(r.name, room, sizeof r.name) && (r.key.len == 16 || r.key.len == 32 || r.key.len == 0);
    p.end(); if (ok) key = r.key; return ok;
}
bool saveKey(Network n, const char* room, const ChannelKey& key) {
    if (!room || strlen(room) >= 32 || (key.len != 0 && key.len != 16 && key.len != 32)) return false;
    char k[12]; makeKey(n, room, k); Preferences p;
    if (!p.begin("forge-keys", false)) return false;
    Record r{};
    if (p.getBytesLength(k) && (p.getBytes(k, &r, sizeof r) != sizeof r || strncmp(r.name, room, sizeof r.name))) {
        p.end(); return false;
    }
    r = {}; snprintf(r.name, sizeof r.name, "%s", room); r.key = key;
    bool ok = p.putBytes(k, &r, sizeof r) == sizeof r;
    p.end(); return ok;
}
void removeKey(Network n, const char* room) {
    char k[12]; makeKey(n, room, k); Preferences p;
    if (!p.begin("forge-keys", false)) return;
    Record r{};
    if (p.getBytesLength(k) == sizeof r && p.getBytes(k, &r, sizeof r) == sizeof r &&
        !strncmp(r.name, room, sizeof r.name)) p.remove(k);
    p.end();
}
}
