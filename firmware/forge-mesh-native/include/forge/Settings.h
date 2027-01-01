#pragma once
#include "forge/Dashboard.h"
namespace forge {
struct DeviceSettings {
    uint8_t brightness = 80, volume = 40;
    uint16_t timeout = 60;
    bool sound = true, wifi = false, bluetooth = false, scan = true;
    int8_t txPower[2] = {10, 10};
    bool rxBoost[2] = {false, false};
    uint16_t preamble[2] = {8, 8};
    uint8_t mtHops = 3;
};
// Radio frequency is stored in kHz to avoid floating point edit drift.
struct RadioSettings {
    uint32_t khz;
    uint8_t bwIndex, sf, cr, sync;
};
inline constexpr float bandwidths[] = {31.25f, 62.5f, 125.f, 250.f, 500.f, 7.81f, 10.42f, 15.63f, 20.83f, 41.67f};
inline constexpr RadioSettings radioDefaults[] = {
    {910525, 1, 7, 5, 0x12}, {913875, 3, 10, 5, 0x2B}
};
bool validRadio(const RadioSettings& r);
Modem modem(const RadioSettings& r);
void applyMtPreset(RadioSettings& r, unsigned preset);
const char* mtPresetName(unsigned preset);
unsigned mtPresetCount();
}
