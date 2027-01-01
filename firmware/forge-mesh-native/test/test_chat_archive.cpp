#include "forge/ChatArchive.h"
#include <cassert>
#include <cstring>
using namespace forge;
int main() {
    RoomChat original, restored;
    assert(original.append("hello"));
    assert(original.append("café"));
    uint8_t data[ChatArchiveSize];
    assert(encodeChatArchive("#test",original,data));
    assert(decodeChatArchive("#test",data,restored));
    assert(restored.count==2 && !strcmp(restored.messages[1],"café"));
    assert(!decodeChatArchive("#other",data,restored));
    data[50]^=1;
    assert(!decodeChatArchive("#test",data,restored));
    assert(!encodeChatArchive("",original,data));
    assert(!encodeChatArchive("12345678901234567890123456789012",original,data));
    for (int i=0;i<10;++i) assert(original.append("more"));
    assert(original.count==MaxMessages);
    assert(encodeChatArchive("#test",original,data));
    assert(decodeChatArchive("#test",data,restored));
    assert(restored.count==MaxMessages);
}
