#include "forge/Rooms.h"
#include <Preferences.h>
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace forge;
int main() {
    RoomChat chat,loaded;
    assert(!loadChat(Network::MeshCore,"Public",loaded));
    assert(chat.append("Hello from phone \xc3\xa9"));
    assert(saveChat(Network::MeshCore,"Public",chat));
    assert(loadChat(Network::MeshCore,"Public",loaded));
    assert(loaded.count==1 && !strcmp(loaded.messages[0],chat.messages[0]));
    Preferences::failWrite=true;
    assert(chat.append("Second"));
    assert(!saveChat(Network::MeshCore,"Public",chat));
    assert(loadChat(Network::MeshCore,"Public",loaded) && loaded.count==2);
    Preferences::failWrite=false;
    assert(saveChat(Network::MeshCore,"Public",loaded));
    removeChat(Network::MeshCore,"Public");
    assert(!loadChat(Network::MeshCore,"Public",loaded));
    struct Legacy { char room[32]; char messages[4][81]; unsigned count; } old{};
    strcpy(old.room,"Legacy"); strcpy(old.messages[0],"Old message"); old.count=1;
    uint32_t hash=2166136261u;
    for (const unsigned char* p=(const unsigned char*)old.room;*p;++p) hash=(hash^*p)*16777619u;
    char key[12]; snprintf(key,sizeof key,"c0%08lx",(unsigned long)hash);
    Preferences prefs; assert(prefs.begin("forge-chat")); assert(prefs.putBytes(key,&old,sizeof old)==sizeof old); prefs.end();
    assert(loadChat(Network::MeshCore,"Legacy",loaded) && loaded.count==1);
    assert(!strcmp(loaded.messages[0],"Old message"));
    assert(loaded.append("New message") && saveChat(Network::MeshCore,"Legacy",loaded));
    puts("Chat storage and migration tests passed");
}
