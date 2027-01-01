#pragma once
#include <cstdio>
#include <cstdint>
inline uint32_t millis() { return 1; }
struct FakeSerial {
    void println(const char*) {}
    template<class... T> void printf(const char*,T...) {}
};
inline FakeSerial Serial;
