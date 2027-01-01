#pragma once
#include "forge/Dashboard.h"
#include <cstddef>
namespace forge {
// Channel keys are explicit. An unconfigured room must never transmit.
struct ChannelKey { uint8_t bytes[32]{}; uint8_t len = 0; };
struct WireText {
    char text[160]{};
    uint32_t sender = 0, id = 0, timestamp = 0;
    uint8_t hops = 0; bool hopsKnown = false;
};
bool loadKey(Network, const char* room, ChannelKey&);
bool saveKey(Network, const char* room, const ChannelKey&);
void removeKey(Network, const char* room);
bool parseKeyHex(const char* hex, ChannelKey& key);
bool parseChannelKey(const char* text, ChannelKey& key);
bool normalizeHashtag(const char* input, char (&out)[32]);
bool hashtagKey(const char* name, ChannelKey& key);
bool encodeCoreText(const ChannelKey&, const char* sender, const char* text,
                    uint32_t timestamp, uint8_t* out, size_t cap, size_t& len);
bool decodeCoreText(const ChannelKey&, const uint8_t* data, size_t len, WireText&);
bool encodeTasticText(const ChannelKey&, const char* channel, uint32_t sender,
                      uint32_t id, const char* text, uint8_t* out, size_t cap, size_t& len, uint8_t hopLimit = 3);
bool decodeTasticText(const ChannelKey&, const char* channel, const uint8_t* data,
                      size_t len, WireText&);
}
