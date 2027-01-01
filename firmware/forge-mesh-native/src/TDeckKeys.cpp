#include "forge/TDeckKeys.h"
#include <Arduino.h>
#include <Wire.h>

namespace forge {
namespace {
constexpr uint8_t Address = 0x55;
bool ready = false;
uint32_t lastAttempt = 0;
bool selectAsciiMode() {
    Wire.beginTransmission(Address);
    Wire.write(uint8_t(0x04));
    return Wire.endTransmission() == 0;
}
uint8_t desired=127;
bool lightDirty=true;
uint32_t lastLightAttempt=0;
}
void beginTDeckKeys() {
    ready = selectAsciiMode();
    lightDirty=true;
    serviceTDeckKeyboardBacklight();
    lastAttempt = millis();
}
void setTDeckKeyboardBacklight(unsigned char level) {
    if (desired!=level) { desired=level; lightDirty=true; lastLightAttempt=0; }
}
void serviceTDeckKeyboardBacklight() {
    if (!lightDirty) return;
    uint32_t now=millis();
    if (lastLightAttempt && uint32_t(now-lastLightAttempt)<500u) return;
    lastLightAttempt=now;
    Wire.beginTransmission(Address);
    Wire.write(uint8_t(0x01)); Wire.write(desired);
    if (Wire.endTransmission()==0) lightDirty=false;
}
int readTDeckKey() {
    if (!ready) {
        if (uint32_t(millis() - lastAttempt) < 2000u) return 0;
        lastAttempt = millis();
        ready = selectAsciiMode();
        if (!ready) return 0;
        lightDirty=true;
    }
    if (Wire.requestFrom(int(Address), 1) != 1) {
        ready = false;
        return 0;
    }
    return Wire.read();
}
}
