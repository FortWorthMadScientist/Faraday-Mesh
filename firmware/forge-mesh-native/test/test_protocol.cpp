#include "forge/Protocol.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace forge;
static size_t unhex(const char* s, uint8_t* out) {
    size_t n = strlen(s) / 2;
    for (size_t i = 0; i < n; ++i) { unsigned v; assert(sscanf(s + 2*i, "%2x", &v) == 1); out[i] = v; }
    return n;
}
int main() {
    ChannelKey key;
    assert(!parseKeyHex("abc", key));
    assert(parseKeyHex("00112233445566778899aabbccddeeff", key));
    uint8_t packet[256]{}, expected[256]{}; size_t n;
    WireText msg;
    assert(encodeCoreText(key, "Forge", "hello", 1700000000, packet, sizeof packet, n));
    size_t e = unhex("1500a85a2b6c8746dd7f856cd0e62c222acd1c47122dcd26618a2ab9d2e4680a4c1d2a5263", expected);
    assert(n == e && !memcmp(packet, expected, n));
    assert(decodeCoreText(key, packet, n, msg) && !strcmp(msg.text, "Forge: hello") && msg.timestamp == 1700000000);
    
    // Path bytes precede the encrypted payload.
    memmove(packet + 4, packet + 2, n - 2); packet[1] = 2; packet[2] = 0x11; packet[3] = 0x22;
    assert(decodeCoreText(key, packet, n + 2, msg) && msg.hopsKnown && msg.hops == 2);
    memmove(packet + 2, packet + 4, n - 2); packet[1] = 0;
    packet[n-1] ^= 1; assert(!decodeCoreText(key, packet, n, msg));
    assert(parseKeyHex("d4f1bb3a20290759f0bcffabcf4e6901", key));
    ChannelKey decoded;
    assert(parseChannelKey("1PG7OiApB1nwvP+rz05pAQ==", decoded));
    assert(decoded.len == key.len && !memcmp(decoded.bytes, key.bytes, key.len));
    assert(!parseChannelKey("1PG7OiApB1nwvP+rz05pA!==", decoded));
    assert(encodeTasticText(key, "LongFast", 0x11223344, 0x12345678, "hello", packet, sizeof packet, n));
    e = unhex("ffffffff443322117856341263080000ab84efc3bfb5fdbc9b", expected);
    assert(n == e && !memcmp(packet, expected, n));
    assert(decodeTasticText(key, "LongFast", packet, n, msg) && !strcmp(msg.text, "hello"));
    assert(msg.sender == 0x11223344 && msg.id == 0x12345678 && msg.hopsKnown && msg.hops == 0);
    packet[12] = (5 << 5) | 2;
    assert(decodeTasticText(key, "LongFast", packet, n, msg) && msg.hopsKnown && msg.hops == 3);
    assert(!decodeTasticText(key, "Wrong", packet, n, msg));
    assert(!decodeTasticText(key, "LongFast", packet, 18, msg));
    assert(hashtagKey("#test", key) && key.len == 16);
    ChannelKey normalizedKey;
    char normalized[32];
    assert(normalizeHashtag("##Radio Ops", normalized) && !strcmp(normalized, "#radioops"));
    assert(hashtagKey("#Radio Ops", normalizedKey));
    assert(hashtagKey("#radioops", key) && !memcmp(key.bytes, normalizedKey.bytes, 16));
    uint8_t expectedTag[16];
    unhex("01735d5de4e6e1edf92342cb4b6e3ed7", expectedTag);
    assert(!memcmp(key.bytes, expectedTag, 16));
    assert(!normalizeHashtag("##  ", normalized));
    assert(parseChannelKey("izOH6cXN6mrJ5e26oRXNcg==", key) && key.len == 16);
    puts("Protocol codec tests passed");
}
