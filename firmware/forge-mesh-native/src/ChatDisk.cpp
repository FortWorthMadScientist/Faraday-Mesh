#include "forge/ChatArchive.h"
#ifdef ARDUINO
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <cerrno>
#include <cstring>
namespace forge {
namespace {
constexpr int SdCs=39;
constexpr const char* Root="/forge-mesh";
constexpr const char* Dir="/forge-mesh/chat";
bool mounted=false;
uint32_t lastAttempt=0;
bool mount() {
    if (mounted && SD.cardType()!=CARD_NONE) return true;
    uint32_t now=millis();
    if (lastAttempt && uint32_t(now-lastAttempt)<30000u) return false;
    lastAttempt=now;
    mounted=SD.begin(SdCs,SPI,4000000) && SD.cardType()!=CARD_NONE;
    if (!mounted) Serial.println("[chat] SD mount failed; history remains in RAM");
    return mounted;
}
void pathFor(Network net,const char* room,char (&path)[64]) {
    uint32_t hash=2166136261u;
    for (const unsigned char* p=reinterpret_cast<const unsigned char*>(room);*p;++p) hash=(hash^*p)*16777619u;
    snprintf(path,sizeof path,"%s/%u%08lx.bin",Dir,index(net),(unsigned long)hash);
}
bool readArchive(const char* path,const char* room,RoomChat& chat) {
    File f=SD.open(path,FILE_READ);
    if (!f) return false;
    uint8_t data[ChatArchiveSize];
    bool ok=f.size()==sizeof data && f.read(data,sizeof data)==sizeof data;
    f.close();
    return ok && decodeChatArchive(room,data,chat);
}
bool ensureDir() {
    return (SD.exists(Root) || SD.mkdir(Root)) && (SD.exists(Dir) || SD.mkdir(Dir));
}
}
bool loadDiskChat(Network net,const char* room,RoomChat& chat) {
    if (!room || !*room || !mount()) return false;
    char path[64],tmp[72],bak[72]; pathFor(net,room,path);
    snprintf(tmp,sizeof tmp,"%s.tmp",path); snprintf(bak,sizeof bak,"%s.bak",path);
    // A complete verified tmp is a newer interrupted commit.
    return readArchive(tmp,room,chat) || readArchive(path,room,chat) || readArchive(bak,room,chat);
}
bool saveDiskChat(Network net,const char* room,const RoomChat& chat) {
    if (!room || !*room || !mount() || !ensureDir()) return false;
    char path[64],tmp[72],bak[72]; pathFor(net,room,path);
    snprintf(tmp,sizeof tmp,"%s.tmp",path); snprintf(bak,sizeof bak,"%s.bak",path);
    RoomChat check;
    // Preserve files with another room's identity. Quarantine damaged files
    // so an interrupted write does not permanently block future saves.
    const char* paths[]={path,bak,tmp};
    for (const char* p:paths) {
        if (!SD.exists(p) || readArchive(p,room,check)) continue;
        File f=SD.open(p,FILE_READ);
        uint8_t header[8+RoomNameSize]{};
        size_t n=f ? f.read(header,sizeof header) : 0;
        if (f) f.close();
        if (n==sizeof header && !memcmp(header,"FMCH",4) &&
            memchr(header+8,0,RoomNameSize) &&
            strcmp(reinterpret_cast<const char*>(header+8),room)) {
            Serial.println("[chat] Room hash collision; preserved");
            return false;
        }
        char bad[80];
        snprintf(bad,sizeof bad,"%s.bad",p);
        if (SD.exists(bad) || !SD.rename(p,bad)) {
            Serial.println("[chat] Damaged archive preserved; recovery required");
            return false;
        }
    }
    // Preserve a recovered temporary copy before opening a new temporary file.
    if (SD.exists(tmp) && !SD.exists(path) && !SD.rename(tmp,path)) return false;
    uint8_t data[ChatArchiveSize];
    if (!encodeChatArchive(room,chat,data)) return false;
    if (SD.exists(tmp) && !SD.remove(tmp)) return false;
    File f=SD.open(tmp,FILE_WRITE);
    if (!f) { Serial.printf("[chat] open failed errno=%d\n",errno); return false; }
    bool written=f.write(data,sizeof data)==sizeof data;
    f.flush(); f.close();
    // Read back exact bytes before touching the prior committed copy.
    File verify=SD.open(tmp,FILE_READ);
    uint8_t copy[ChatArchiveSize];
    bool valid=verify && verify.size()==sizeof copy && verify.read(copy,sizeof copy)==sizeof copy &&
               !memcmp(copy,data,sizeof copy);
    if (verify) verify.close();
    if (!written || !valid) {
        Serial.printf("[chat] write/verify failed errno=%d\n",errno);
        SD.remove(tmp); return false;
    }
    if (SD.exists(path)) {
        if (SD.exists(bak) && !SD.remove(bak)) return false;
        if (!SD.rename(path,bak)) return false;
    }
    if (!SD.rename(tmp,path)) {
        if (!SD.exists(path) && SD.exists(bak)) SD.rename(bak,path);
        Serial.printf("[chat] commit rename failed errno=%d\n",errno); return false;
    }
    return true;
}
void removeDiskChat(Network net,const char* room) {
    if (!room || !*room || !mount()) return;
    char path[64],tmp[72],bak[72]; pathFor(net,room,path);
    snprintf(tmp,sizeof tmp,"%s.tmp",path); snprintf(bak,sizeof bak,"%s.bak",path);
    RoomChat check;
    const char* paths[]={path,tmp,bak};
    for (const char* p:paths) if (readArchive(p,room,check)) SD.remove(p);
}
}
#endif
