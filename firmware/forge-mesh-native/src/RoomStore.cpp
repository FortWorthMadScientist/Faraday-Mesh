#include "forge/Rooms.h"
#include "forge/ChatArchive.h"
#include <Preferences.h>
#include <cstring>
namespace forge {
namespace {
struct SavedChat {
    char room[RoomNameSize];
    RoomChat chat;
};
// Keep recent conversations usable if NVS is temporarily full.
struct CachedChat {
    bool valid=false;
    Network network=Network::MeshCore;
    char room[RoomNameSize]{};
    RoomChat chat{};
};
CachedChat cache[4];
unsigned nextCache=0;
CachedChat* cached(Network network,const char* room) {
    for (auto& c:cache) if (c.valid && c.network==network && !strcmp(c.room,room)) return &c;
    return nullptr;
}
void cacheChat(Network network,const char* room,const RoomChat& chat) {
    CachedChat* c=cached(network,room);
    if (!c) c=&cache[nextCache++%4];
    c->valid=true; c->network=network;
    snprintf(c->room,sizeof c->room,"%s",room); c->chat=chat;
}
struct LegacyChat {
    char room[RoomNameSize];
    char messages[MaxMessages][81];
    unsigned count;
};
void chatKey(Network network, const char* room, char (&key)[12]) {
    uint32_t hash = 2166136261u;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(room); *p; ++p)
        hash = (hash ^ *p) * 16777619u;
    snprintf(key, sizeof key, "c%u%08lx", index(network), (unsigned long)hash);
}
}
bool loadChat(Network network, const char* room, RoomChat& chat) {
    chat = {};
    if (!room || !*room) return false;
    if (auto* c=cached(network,room)) { chat=c->chat; return true; }
    #ifdef ARDUINO
    if (loadDiskChat(network,room,chat)) { cacheChat(network,room,chat); return true; }
    #endif
    char key[12]; chatKey(network, room, key);
    Preferences p;
    if (!p.begin("forge-chat", true)) return false;
    SavedChat saved{};
    size_t length=p.getBytesLength(key);
    bool ok=false;
    if (length==sizeof saved) ok=p.getBytes(key,&saved,sizeof saved)==sizeof saved;
    else if (length==sizeof(LegacyChat)) {
        LegacyChat old{};
        if (p.getBytes(key,&old,sizeof old)==sizeof old && !strncmp(old.room,room,RoomNameSize) && old.count<=MaxMessages) {
            snprintf(saved.room,sizeof saved.room,"%s",old.room);
            for (unsigned i=0;i<old.count;++i) {
                old.messages[i][80]=0;
                if (!saved.chat.append(old.messages[i])) { p.end(); return false; }
            }
            ok=true;
        }
    }
    p.end();
    if (!ok || strncmp(saved.room,room,RoomNameSize) || saved.chat.count>MaxMessages) return false;
    for (unsigned i=0;i<saved.chat.count;++i) {
        saved.chat.messages[i][MessageSize-1]=0;
        if (!chat.append(saved.chat.messages[i])) { chat={}; return false; }
    }
    cacheChat(network,room,chat);
    return true;
}
bool saveChat(Network network, const char* room, const RoomChat& chat) {
    if (!room || !*room || strlen(room)>=RoomNameSize) return false;
    cacheChat(network,room,chat);
    #ifdef ARDUINO
    // NVS is shared with settings and identity; leave it untouched for chat.
    return saveDiskChat(network,room,chat);
    #endif
    char key[12]; chatKey(network, room, key);
    Preferences p;
    if (!p.begin("forge-chat", false)) return false;
    SavedChat saved{};
    snprintf(saved.room, sizeof saved.room, "%s", room);
    saved.chat = chat;
    bool ok = true;
    if (p.getBytesLength(key)) {
        size_t length=p.getBytesLength(key);
        if (length!=sizeof(SavedChat) && length!=sizeof(LegacyChat)) ok=false;
        else {
            char storedRoom[RoomNameSize]{};
            // Read the whole blob because NVS cannot read a partial blob.
            if (length==sizeof(LegacyChat)) {
                LegacyChat old{}; ok=p.getBytes(key,&old,sizeof old)==sizeof old;
                memcpy(storedRoom,old.room,sizeof storedRoom);
            } else {
                SavedChat old{}; ok=p.getBytes(key,&old,sizeof old)==sizeof old;
                memcpy(storedRoom,old.room,sizeof storedRoom);
            }
            ok=ok && !strncmp(storedRoom,room,RoomNameSize);
        }
    }
    if (ok) ok = p.putBytes(key, &saved, sizeof saved) == sizeof saved;
    p.end(); return ok;
}
void removeChat(Network network, const char* room) {
    if (auto* c=cached(network,room)) c->valid=false;
    #ifdef ARDUINO
    removeDiskChat(network,room);
    #endif
    char key[12]; chatKey(network, room, key);
    Preferences p;
    if (!p.begin("forge-chat", false)) return;
    SavedChat saved{};
    if (p.getBytesLength(key)==sizeof saved &&
        p.getBytes(key,&saved,sizeof saved)==sizeof saved && !strncmp(saved.room,room,RoomNameSize)) p.remove(key);
    else {
        LegacyChat old{};
        if (p.getBytesLength(key)==sizeof old && p.getBytes(key,&old,sizeof old)==sizeof old &&
            !strncmp(old.room,room,RoomNameSize)) p.remove(key);
    }
    p.end();
}
void loadRooms(RoomList (&rooms)[2]) {
    Preferences p;
    if (!p.begin("forge-rooms", true)) return;
    for (unsigned n = 0; n < 2; ++n) {
        char key[12]; snprintf(key, sizeof key, "room%u", n);
        size_t bytes = p.getBytesLength(key);
        char names[MaxRooms][RoomNameSize]{};
        if (bytes != sizeof names || p.getBytes(key, names, sizeof names) != sizeof names) continue;
        for (unsigned i = 0; i < MaxRooms; ++i) {
            names[i][RoomNameSize - 1] = 0;
            if (names[i][0]) rooms[n].add(names[i]);
        }
    }
    p.end();
}
bool saveRooms(const RoomList (&rooms)[2]) {
    Preferences p;
    if (!p.begin("forge-rooms", false)) return false;
    bool ok = true;
    for (unsigned n = 0; n < 2; ++n) {
        char key[12]; snprintf(key, sizeof key, "room%u", n);
        ok &= p.putBytes(key, rooms[n].names, sizeof rooms[n].names) == sizeof rooms[n].names;
    }
    p.end(); return ok;
}
}
