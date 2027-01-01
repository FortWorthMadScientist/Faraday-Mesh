#pragma once
#include "forge/Protocol.h"
#include "forge/Rooms.h"
#include "forge/Contacts.h"
namespace forge {
constexpr size_t CompanionMaxFrame = 180;
struct CompanionFrame { size_t len = 0; uint8_t bytes[CompanionMaxFrame]{}; };
struct CoreInfo {
    uint8_t publicKey[32]{};
    char name[32] = "Forge Mesh";
    uint32_t frequencyKhz = 0, bandwidthHz = 0;
    uint8_t sf = 0, cr = 0, power = 0, maxPower = 22;
    int32_t latitude = 0, longitude = 0;
    uint8_t locationPolicy = 0, manualContacts = 0;
};
// All methods run on the application/radio loop. No BLE callback may access the radio.
class CompanionHost {
public:
    virtual ~CompanionHost() = default;
    virtual bool info(CoreInfo&) = 0;
    virtual bool setName(const char*) = 0;
    virtual bool setRadio(uint32_t khz, uint32_t hz, uint8_t sf, uint8_t cr) = 0;
    virtual bool setPower(int8_t) = 0;
    virtual unsigned contactCount() = 0;
    virtual bool contactAt(unsigned,Contact&) = 0;
    virtual bool removeContact(const uint8_t key[32]) = 0;
    virtual uint8_t autoAdd() = 0;
    virtual uint8_t contactHops() = 0;
    virtual bool setOther(bool manual, bool shareLocation) = 0;
    virtual bool setAutoAdd(uint8_t mask,uint8_t hops) = 0;
    virtual uint16_t batteryMv() = 0;
    virtual uint32_t uptime() = 0;
    virtual uint32_t clock() = 0;
    virtual bool setClock(uint32_t) = 0;
    virtual bool advertise(bool flood) = 0;
    virtual bool channel(unsigned, char (&name)[RoomNameSize], ChannelKey&) = 0;
    virtual bool setChannel(unsigned, const char*, const ChannelKey&) = 0;
    virtual bool sendChannel(unsigned, uint32_t timestamp, const char*) = 0;
    virtual bool popMessage(CompanionFrame&) = 0;
};
// Produces one reply except contact enumeration, which produces start and end.
unsigned companionCommand(CompanionHost&, const uint8_t*, size_t, CompanionFrame (&reply)[2]);
CompanionFrame companionContact(const Contact&,uint8_t code=3);
CompanionFrame companionChannelMessage(unsigned channel, uint8_t path, float snr,
                                      uint32_t timestamp, const char* text);
}
