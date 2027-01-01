#pragma once
#include "forge/Rooms.h"
namespace forge {
constexpr size_t ChatArchiveSize=8+RoomNameSize+MaxMessages*MessageSize+4;
// Fixed-width, versioned, checksummed format. The room name guards hash collisions.
bool encodeChatArchive(const char* room,const RoomChat& chat,uint8_t (&out)[ChatArchiveSize]);
bool decodeChatArchive(const char* room,const uint8_t (&data)[ChatArchiveSize],RoomChat& chat);
#ifdef ARDUINO
bool loadDiskChat(Network,const char*,RoomChat&);
bool saveDiskChat(Network,const char*,const RoomChat&);
void removeDiskChat(Network,const char*);
#endif
}
