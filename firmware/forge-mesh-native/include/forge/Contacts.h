#pragma once
#include "forge/Protocol.h"
namespace forge {
constexpr unsigned MaxContacts=32;
struct Contact {
    uint8_t publicKey[32]{};
    char name[32]{};
    uint32_t advertised=0, lastModified=0;
    int32_t latitude=0, longitude=0;
    uint8_t type=0, flags=0;
};
struct ContactBook {
    Contact items[MaxContacts]{};
    unsigned count=0;
    uint8_t autoAdd=0x1e, maxHops=0; // zero means no hop limit
    int find(const uint8_t key[32]) const;
    // Return index of changed contact, -1 for ignored. Requires a signed advert.
    int ingest(const uint8_t* packet,size_t len,uint32_t now,bool& added);
    bool remove(const uint8_t key[32]);
};
bool loadContacts(ContactBook&);
bool saveContacts(const ContactBook&);
}
