#include "forge/Rooms.h"
#include <cstring>
#include <cctype>
namespace forge {
void copyChatText(char* dest, size_t capacity, const char* text, bool asciiDisplay) {
    if (!dest || !capacity) return;
    size_t out=0; dest[0]=0;
    if (!text) return;
    const auto* p=reinterpret_cast<const unsigned char*>(text);
    while (*p && out+1<capacity) {
        unsigned char c=*p;
        if (c<128) {
            dest[out++]=(c>=32 && c<127)?char(c):(c=='\n' || c=='\r' || c=='\t')?' ':'?';
            ++p; continue;
        }
        unsigned n=c>=0xc2 && c<=0xdf?2:c>=0xe0 && c<=0xef?3:c>=0xf0 && c<=0xf4?4:0;
        bool valid=n!=0;
        for (unsigned i=1;valid && i<n;++i) if (!p[i] || (p[i]&0xc0)!=0x80) valid=false;
        if (valid && ((c==0xe0 && p[1]<0xa0) || (c==0xed && p[1]>=0xa0) ||
                      (c==0xf0 && p[1]<0x90) || (c==0xf4 && p[1]>=0x90))) valid=false;
        if (!valid) { dest[out++]='?'; ++p; continue; }
        if (asciiDisplay) { dest[out++]='?'; p+=n; continue; }
        if (out+n>=capacity) break;
        for (unsigned i=0;i<n;++i) dest[out++]=char(*p++);
    }
    dest[out]=0;
}
bool RoomChat::append(const char* message) {
    if (!message || !*message || strlen(message)>=MessageSize) return false;
    char cleaned[MessageSize]; copyChatText(cleaned,sizeof cleaned,message);
    bool visible=false;
    for (const char* p=cleaned;*p;++p) if (*p!=' ') visible=true;
    if (!visible) return false;
    if (count>=MaxMessages) {
        for (unsigned i=1;i<MaxMessages;++i) memcpy(messages[i-1],messages[i],MessageSize);
        count=MaxMessages-1;
    }
    memset(messages[count],0,MessageSize);
    memcpy(messages[count++],cleaned,strlen(cleaned));
    return true;
}
bool RoomList::add(const char* input) {
    if (!input || count >= MaxRooms) return false;
    while (*input == ' ') ++input;
    size_t len = strlen(input);
    while (len && input[len - 1] == ' ') --len;
    if (!len || len >= RoomNameSize) return false;
    for (size_t i = 0; i < len; ++i)
        if (static_cast<unsigned char>(input[i]) < 32 || static_cast<unsigned char>(input[i]) > 126) return false;
    char cleaned[RoomNameSize]{};
    memcpy(cleaned, input, len);
    for (unsigned i = 0; i < count; ++i) {
        size_t j = 0;
        while (cleaned[j] && names[i][j] &&
               std::tolower((unsigned char)cleaned[j]) == std::tolower((unsigned char)names[i][j])) ++j;
        if (!cleaned[j] && !names[i][j]) return false;
    }
    memcpy(names[count++], cleaned, RoomNameSize);
    return true;
}
bool RoomList::remove(unsigned i) {
    if (i >= count) return false;
    for (unsigned j = i + 1; j < count; ++j) memcpy(names[j - 1], names[j], RoomNameSize);
    memset(names[--count], 0, RoomNameSize);
    return true;
}
}
