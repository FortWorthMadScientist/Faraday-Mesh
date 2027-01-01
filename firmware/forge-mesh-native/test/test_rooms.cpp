#include "forge/Rooms.h"
#include "forge/TouchList.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace forge;
int main() {
    RoomChat chat;
    assert(!chat.append("   ") && !chat.append(nullptr));
    for (unsigned i = 0; i < MaxMessages + 1; ++i) {
        char message[16]; snprintf(message, sizeof message, "Message %u", i);
        assert(chat.append(message));
    }
    assert(chat.count == MaxMessages && !strcmp(chat.messages[0], "Message 1"));
    RoomChat unicode;
    assert(unicode.append("Hello \xc3\xa9 \xf0\x9f\x93\xa1"));
    assert(!strcmp(unicode.messages[0],"Hello \xc3\xa9 \xf0\x9f\x93\xa1"));
    char display[20]; copyChatText(display,sizeof display,unicode.messages[0],true);
    assert(!strcmp(display,"Hello ? ?"));
    char small[4]; copyChatText(small,sizeof small,"a\xc3\xa9Z");
    assert(!strcmp(small,"a\xc3\xa9"));
    assert(unicode.append("one\ntwo") && !strcmp(unicode.messages[1],"one two"));
    RoomList core, mt;
    assert(!core.add("") && !core.add("   "));
    assert(core.add("  Dispatch  "));
    assert(!strcmp(core.names[0], "Dispatch"));
    assert(!core.add("dispatch"));
    assert(mt.add("Dispatch")); // independent lists
    assert(core.add("Weather"));
    assert(core.remove(0) && !strcmp(core.names[0], "Weather"));
    assert(!core.remove(1));
    char longName[33]; memset(longName, 'a', 32); longName[32] = 0;
    assert(!core.add(longName));
    for (unsigned i = 1; i < MaxRooms; ++i) {
        char s[16]; snprintf(s, sizeof s, "Room %u", i); assert(core.add(s));
    }
    assert(!core.add("Overflow"));
    assert(listMaxScroll(0) == 0 && listMaxScroll(8) == 151);
    assert(listDragOffset(0, 150, 90, 8) == 60);
    assert(listDragOffset(60, 90, 200, 8) == 0);
    assert(listDragOffset(0, 190, 42, 8) == 148);
    assert(listDragOffset(0, 190, 0, 8) == 151);
    assert(listRowAt(42, 0, 8) == 0);
    assert(listRowAt(42, 60, 8) == 1);
    assert(listRowAt(194, 151, 8) == 7);
    assert(listRowAt(195, 151, 8) == -1);
    puts("Room and scrolling tests passed");
}
