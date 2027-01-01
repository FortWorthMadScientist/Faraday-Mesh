#include <initializer_list>
#include "forge/Advert.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <openssl/evp.h>
#include "ed_25519.h"
using namespace forge;
int main() {
    uint8_t seed[32]{}, pub[32], priv[64], packet[256], message[80];
    ed25519_create_keypair(pub, priv, seed);
    size_t len = 0;
    for (bool flood : {false, true}) {
        assert(coreAdvert(pub, priv, "Forge Mesh", 1700000000, flood, packet, sizeof packet, len));
        assert(len == 113 && packet[0] == (flood ? 0x11 : 0x12) && packet[1] == 0);
        assert(!memcmp(packet + 2, pub, 32) && packet[102] == 0x81);
        memcpy(message, packet + 2, 36); memcpy(message + 36, packet + 102, len - 102);
        EVP_PKEY* key = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, pub, 32);
        EVP_MD_CTX* ctx = EVP_MD_CTX_new();
        assert(key && ctx && EVP_DigestVerifyInit(ctx, nullptr, nullptr, nullptr, key) == 1);
        assert(EVP_DigestVerify(ctx, packet + 38, 64, message, 36 + len - 102) == 1);
        EVP_MD_CTX_free(ctx); EVP_PKEY_free(key);
    }
    ChannelKey channel; assert(parseKeyHex("00112233445566778899aabbccddeeff", channel));
    assert(tasticAdvert(channel, "LongFast", 0x12345678, 42, 3, packet, sizeof packet, len));
    assert(packet[12] == 0x63);
    assert(tasticAdvert(channel, "LongFast", 0x12345678, 43, 0, packet, sizeof packet, len));
    assert(packet[12] == 0);
    puts("Advert tests passed");
}
