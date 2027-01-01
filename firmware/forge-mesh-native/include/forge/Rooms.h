#pragma once
#include "forge/Dashboard.h"
#include <cstddef>
namespace forge {
constexpr unsigned MaxRooms = 16, RoomNameSize = 32;
constexpr unsigned MaxMessages = 4, MessageSize = 151;
// Copies UTF-8 without splitting a code point; line breaks become spaces.
void copyChatText(char* dest, size_t capacity, const char* text, bool asciiDisplay = false);
struct RoomChat {
    char messages[MaxMessages][MessageSize]{};
    unsigned count = 0;
    bool append(const char* message);
};
bool loadChat(Network network, const char* room, RoomChat& chat);
bool saveChat(Network network, const char* room, const RoomChat& chat);
void removeChat(Network network, const char* room);
struct RoomList {
    char names[MaxRooms][RoomNameSize]{};
    unsigned count = 0;
    bool add(const char* name);
    bool remove(unsigned index);
};
void loadRooms(RoomList (&rooms)[2]);
bool saveRooms(const RoomList (&rooms)[2]);
}
