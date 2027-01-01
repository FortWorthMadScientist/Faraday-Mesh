#pragma once
#include "forge/Protocol.h"
namespace forge {
bool coreAdvert(const uint8_t pub[32], const uint8_t priv[64], const char* name,
                uint32_t timestamp, bool flood, uint8_t* out, size_t cap, size_t& len, const Position* position = nullptr);
bool tasticAdvert(const ChannelKey&, const char* channel, uint32_t node, uint32_t id,
                  uint8_t hops, uint8_t* out, size_t cap, size_t& len, const char* name = "Forge Mesh", const char* shortName = "Frg");
#ifdef ARDUINO
bool loadIdentity(uint8_t pub[32], uint8_t priv[64]);
#endif
}
