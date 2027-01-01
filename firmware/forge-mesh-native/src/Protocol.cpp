#include "forge/Protocol.h"
#include <cstring>
#include <cstdio>
#ifdef ARDUINO
#include <mbedtls/aes.h>
#include <mbedtls/md.h>
#else
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>
#endif
namespace forge {
namespace {
uint32_t read32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
void write32(uint8_t* p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) p[i] = uint8_t(v >> (8 * i));
}
int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
bool sha(const uint8_t* p, size_t n, uint8_t* out) {
#ifdef ARDUINO
    return mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), p, n, out) == 0;
#else
    return SHA256(p, n, out) != nullptr;
#endif
}
bool mac(const ChannelKey& key, const uint8_t* p, size_t n, uint8_t* out) {
#ifdef ARDUINO
    return mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key.bytes, key.len, p, n, out) == 0;
#else
    unsigned size = 0;
    return HMAC(EVP_sha256(), key.bytes, key.len, p, n, out, &size) != nullptr && size == 32;
#endif
}
bool aesBlock(const ChannelKey& key, const uint8_t* in, uint8_t* out, size_t n, bool encrypt) {
    if (n % 16) return false;
#ifdef ARDUINO
    mbedtls_aes_context ctx; mbedtls_aes_init(&ctx);
    int rc = encrypt ? mbedtls_aes_setkey_enc(&ctx, key.bytes, 128) :
                       mbedtls_aes_setkey_dec(&ctx, key.bytes, 128);
    for (size_t i = 0; !rc && i < n; i += 16)
        rc = mbedtls_aes_crypt_ecb(&ctx, encrypt ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, in+i, out+i);
    mbedtls_aes_free(&ctx); return rc == 0;
#else
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;
    int written = 0, tail = 0;
    bool ok = EVP_CipherInit_ex(ctx, EVP_aes_128_ecb(), nullptr, key.bytes, nullptr, encrypt) == 1 &&
              EVP_CIPHER_CTX_set_padding(ctx, 0) == 1 &&
              EVP_CipherUpdate(ctx, out, &written, in, int(n)) == 1 &&
              EVP_CipherFinal_ex(ctx, out + written, &tail) == 1 && size_t(written + tail) == n;
    EVP_CIPHER_CTX_free(ctx); return ok;
#endif
}
bool ctr(const ChannelKey& key, uint32_t from, uint32_t id, uint8_t* data, size_t n) {
    if (key.len == 0) return true;
    if (key.len != 16 && key.len != 32) return false;
    uint8_t nonce[16]{}; write32(nonce, id); write32(nonce + 8, from);
#ifdef ARDUINO
    mbedtls_aes_context ctx; mbedtls_aes_init(&ctx);
    uint8_t stream[16]{}; size_t offset = 0;
    int rc = mbedtls_aes_setkey_enc(&ctx, key.bytes, key.len * 8);
    if (!rc) rc = mbedtls_aes_crypt_ctr(&ctx, n, &offset, nonce, stream, data, data);
    mbedtls_aes_free(&ctx); return rc == 0;
#else
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;
    int written = 0, tail = 0;
    bool ok = EVP_EncryptInit_ex(ctx, key.len == 16 ? EVP_aes_128_ctr() : EVP_aes_256_ctr(), nullptr, key.bytes, nonce) == 1 &&
              EVP_EncryptUpdate(ctx, data, &written, data, int(n)) == 1 &&
              EVP_EncryptFinal_ex(ctx, data + written, &tail) == 1;
    EVP_CIPHER_CTX_free(ctx); return ok;
#endif
}
uint8_t mtHash(const ChannelKey& key, const char* name) {
    uint8_t h = 0;
    for (const char* p = name; *p; ++p) h ^= uint8_t(*p);
    for (unsigned i = 0; i < key.len; ++i) h ^= key.bytes[i];
    return h;
}
bool keyOk(const ChannelKey& k) { return k.len == 16 || k.len == 32; }
bool appendVar(const uint8_t* p, size_t n, size_t& pos, uint64_t& v) {
    v = 0;
    for (unsigned shift = 0; shift < 64 && pos < n; shift += 7) {
        uint8_t b = p[pos++]; v |= uint64_t(b & 127) << shift;
        if (!(b & 128)) return true;
    }
    return false;
}
}
bool parseKeyHex(const char* hex, ChannelKey& key) {
    if (!hex) return false;
    size_t n = strlen(hex);
    if (n != 32 && n != 64) return false;
    ChannelKey tmp{}; tmp.len = n / 2;
    for (size_t i = 0; i < tmp.len; ++i) {
        int a = hexDigit(hex[2*i]), b = hexDigit(hex[2*i+1]);
        if (a < 0 || b < 0) return false;
        tmp.bytes[i] = uint8_t(a * 16 + b);
    }
    key = tmp; return true;
}
bool parseChannelKey(const char* text, ChannelKey& key) {
    if (parseKeyHex(text, key)) return true;
    if (!text) return false;
    size_t n = strlen(text);
    if (n != 24 && n != 44) return false;
    auto digit = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    ChannelKey result{};
    uint32_t bits = 0; unsigned count = 0; bool padding = false;
    for (size_t i = 0; i < n; ++i) {
        if (text[i] == '=') {
            if (i < n - 2) return false;
            padding = true; continue;
        }
        int v = digit(text[i]);
        if (v < 0 || padding) return false;
        bits = (bits << 6) | unsigned(v); count += 6;
        if (count >= 8) {
            count -= 8;
            if (result.len >= sizeof result.bytes) return false;
            result.bytes[result.len++] = uint8_t(bits >> count);
        }
    }
    if ((result.len != 16 && result.len != 32) || (count && (bits & ((1u << count) - 1)))) return false;
    key = result; return true;
}
bool normalizeHashtag(const char* input, char (&out)[32]) {
    if (!input) return false;
    char normalized[32]{'#', 0};
    while (*input == '#') ++input;
    size_t n = 1;
    for (; *input; ++input) {
        char c = *input;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        if (c < 33 || c > 126 || n >= sizeof normalized - 1) return false;
        normalized[n++] = c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c;
    }
    if (n == 1) return false;
    memcpy(out, normalized, sizeof normalized); return true;
}
bool hashtagKey(const char* name, ChannelKey& key) {
    char normalized[32];
    if (!name || *name != '#' || !normalizeHashtag(name, normalized)) return false;
    uint8_t digest[32];
    if (!sha(reinterpret_cast<const uint8_t*>(normalized), strlen(normalized), digest)) return false;
    key = {}; key.len = 16; memcpy(key.bytes, digest, 16); return true;
}
bool encodeCoreText(const ChannelKey& key, const char* sender, const char* text,
                    uint32_t timestamp, uint8_t* out, size_t cap, size_t& len) {
    len = 0;
    if (!keyOk(key) || !sender || !*sender || !text || !*text || !out || !timestamp) return false;
    uint8_t plain[176]{}, digest[32], tag[32];
    int n = snprintf(reinterpret_cast<char*>(plain + 5), sizeof plain - 5, "%s: %s", sender, text);
    if (n < 0 || n > 150) return false;
    write32(plain, timestamp); // byte 4 is the plain-text type
    size_t padded = (size_t(n + 5) + 15) & ~size_t(15);
    if (cap < padded + 5 || !sha(key.bytes, key.len, digest)) return false;
    out[0] = 0x15; out[1] = 0; // group text, flood, empty one-byte-hash path
    out[2] = digest[0];
    if (!aesBlock(key, plain, out + 5, padded, true) || !mac(key, out + 5, padded, tag)) return false;
    memcpy(out + 3, tag, 2); len = padded + 5; return true;
}
bool decodeCoreText(const ChannelKey& key, const uint8_t* data, size_t n, WireText& out) {
    if (!keyOk(key) || !data || n < 21 || (data[0] >> 6) || ((data[0] >> 2) & 15) != 5) return false;
    size_t pos = 1;
    unsigned route = data[0] & 3;
    if (route == 0 || route == 3) pos += 4;
    if (pos >= n) return false;
    uint8_t path = data[pos++]; size_t pathBytes = size_t((path >> 6) + 1) * (path & 63);
    if (pathBytes > 64 || pos + pathBytes + 3 >= n) return false;
    pos += pathBytes;
    uint8_t digest[32], tag[32];
    if (!sha(key.bytes, key.len, digest) || data[pos++] != digest[0]) return false;
    size_t enc = n - pos - 2;
    if (enc > 176 || enc % 16 || !mac(key, data + pos + 2, enc, tag)) return false;
    if ((tag[0] ^ data[pos]) | (tag[1] ^ data[pos + 1])) return false;
    uint8_t plain[177]{};
    if (!aesBlock(key, data + pos + 2, plain, enc, false) || enc < 6 || (plain[4] >> 2)) return false;
    out = {}; out.timestamp = read32(plain); out.hops = path & 63; out.hopsKnown = true;
    size_t chars = 0; while (chars < enc - 5 && plain[5 + chars]) ++chars;
    if (!chars || chars >= sizeof out.text) return false;
    memcpy(out.text, plain + 5, chars); return true;
}
bool encodeTasticText(const ChannelKey& key, const char* channel, uint32_t sender,
                      uint32_t id, const char* text, uint8_t* out, size_t cap, size_t& len, uint8_t hopLimit) {
    len = 0;
    if ((!keyOk(key) && key.len != 0) || !channel || !*channel || !sender || !id || !text || !out) return false;
    size_t n = strlen(text);
    if (!n || n > 150 || cap < 19 + n) return false;
    write32(out, 0xffffffffu); write32(out + 4, sender); write32(out + 8, id);
    if (hopLimit > 7) return false;
    out[12] = (hopLimit << 5) | hopLimit;
    out[13] = mtHash(key, channel); out[14] = 0; out[15] = 0;
    out[16] = 0x08; out[17] = 0x01; out[18] = 0x12; // TEXT_MESSAGE_APP, payload
    size_t pos = 19;
    if (n >= 128) { if (cap < 21 + n) return false; out[pos++] = uint8_t(n | 128); out[pos++] = uint8_t(n >> 7); }
    else { if (cap < 20 + n) return false; out[pos++] = uint8_t(n); }
    memcpy(out + pos, text, n); pos += n;
    if (!ctr(key, sender, id, out + 16, pos - 16)) return false;
    len = pos; return true;
}
bool decodeTasticText(const ChannelKey& key, const char* channel, const uint8_t* data,
                      size_t n, WireText& out) {
    if ((!keyOk(key) && key.len != 0) || !channel || !data || n < 20 || n > 255 ||
        data[13] != mtHash(key, channel)) return false;
    uint32_t id = read32(data + 8), from = read32(data + 4), to = read32(data);
    if (!id || !from || (to != 0xffffffffu)) return false;
    uint8_t plain[255]; memcpy(plain, data + 16, n - 16);
    if (!ctr(key, from, id, plain, n - 16)) return false;
    size_t pos = 0, size = n - 16, textPos = 0, textLen = 0; bool port = false;
    while (pos < size) {
        uint64_t tag, v;
        if (!appendVar(plain, size, pos, tag) || !tag) return false;
        unsigned wire = tag & 7, field = tag >> 3;
        if (wire == 0) {
            if (!appendVar(plain, size, pos, v)) return false;
            if (field == 1) port = v == 1;
        } else if (wire == 2) {
            if (!appendVar(plain, size, pos, v) || v > size - pos) return false;
            if (field == 2) { textPos = pos; textLen = size_t(v); }
            pos += size_t(v);
        } else if (wire == 5) { if (size - pos < 4) return false; pos += 4; }
        else if (wire == 1) { if (size - pos < 8) return false; pos += 8; }
        else return false;
    }
    if (!port || !textLen || textLen >= sizeof out.text) return false;
    out = {}; out.sender = from; out.id = id;
    unsigned start = data[12] >> 5, remaining = data[12] & 7;
    if (start && start >= remaining) { out.hopsKnown = true; out.hops = start - remaining; }
    memcpy(out.text, plain + textPos, textLen); return true;
}
}

namespace forge {
bool tasticAdvert(const ChannelKey& key, const char* channel, uint32_t node, uint32_t id,
                  uint8_t hops, uint8_t* out, size_t cap, size_t& len, const char* name, const char* shortName) {
    len = 0;
    if (!name || !shortName || !*name || !*shortName || strlen(name)>24 || strlen(shortName)>4) return false;
    if ((!keyOk(key) && key.len != 0) || !channel || !*channel || !node || !id ||
        hops > 7 || !out || cap < 80) return false;
    char nodeId[12]; snprintf(nodeId, sizeof nodeId, "!%08lx", (unsigned long)node);
    uint8_t user[64]; size_t u = 0;
    auto field = [&](uint8_t tag, const char* value) {
        size_t n = strlen(value); user[u++] = tag; user[u++] = uint8_t(n);
        memcpy(user + u, value, n); u += n;
    };
    field(0x0a, nodeId); field(0x12, name); field(0x1a, shortName);
    write32(out, 0xffffffffu); write32(out + 4, node); write32(out + 8, id);
    out[12] = (hops << 5) | hops; out[13] = mtHash(key, channel);
    out[14] = out[15] = 0;
    out[16] = 0x08; out[17] = 0x04; out[18] = 0x12; out[19] = uint8_t(u);
    memcpy(out + 20, user, u);
    if (!ctr(key, node, id, out + 16, u + 4)) return false;
    len = u + 20; return true;
}
}
