#include "forge/ChatArchive.h"
#include <cstring>
namespace forge {
namespace {
uint32_t crc32(const uint8_t* p,size_t n) {
    uint32_t crc=0xffffffffu;
    for (size_t i=0;i<n;++i) {
        crc^=p[i];
        for (unsigned j=0;j<8;++j) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
}
bool encodeChatArchive(const char* room,const RoomChat& chat,uint8_t (&out)[ChatArchiveSize]) {
    if (!room || !*room || strlen(room)>=RoomNameSize || chat.count>MaxMessages) return false;
    memset(out,0,sizeof out); memcpy(out,"FMCH",4); out[4]=1; out[5]=chat.count;
    memcpy(out+8,room,strlen(room));
    for (unsigned i=0;i<chat.count;++i) {
        if (!memchr(chat.messages[i],0,MessageSize)) return false;
        memcpy(out+8+RoomNameSize+i*MessageSize,chat.messages[i],strlen(chat.messages[i]));
    }
    uint32_t crc=crc32(out,sizeof out-4);
    for (unsigned i=0;i<4;++i) out[sizeof out-4+i]=uint8_t(crc>>(8*i));
    return true;
}
bool decodeChatArchive(const char* room,const uint8_t (&data)[ChatArchiveSize],RoomChat& chat) {
    if (!room || !*room || strlen(room)>=RoomNameSize || memcmp(data,"FMCH",4) ||
        data[4]!=1 || data[5]>MaxMessages || !memchr(data+8,0,RoomNameSize) ||
        strcmp(reinterpret_cast<const char*>(data+8),room)) return false;
    uint32_t crc=0;
    for (unsigned i=0;i<4;++i) crc|=uint32_t(data[sizeof data-4+i])<<(8*i);
    if (crc!=crc32(data,sizeof data-4)) return false;
    RoomChat result;
    for (unsigned i=0;i<data[5];++i) {
        const char* msg=reinterpret_cast<const char*>(data+8+RoomNameSize+i*MessageSize);
        if (!memchr(msg,0,MessageSize) || !result.append(msg)) return false;
    }
    chat=result; return true;
}
}
