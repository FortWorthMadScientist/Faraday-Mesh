#include "forge/Settings.h"
namespace forge {
struct Preset { const char* name; uint8_t bw, sf, cr; };
static constexpr Preset presets[] = {
    {"LongFast",3,11,5}, {"LongSlow",2,12,8}, {"LongModerate",2,11,8},
    {"LongTurbo",4,11,8}, {"MediumSlow",3,10,5}, {"MediumFast",3,9,5},
    {"ShortSlow",3,8,5}, {"ShortFast",3,7,5}, {"ShortTurbo",4,7,5},
    {"MediumTurbo",4,9,5}, {"LiteFast",2,9,5}, {"LiteSlow",2,10,5},
    {"NarrowFast",1,7,6}, {"NarrowSlow",1,8,6}, {"TinyFast",7,7,5}, {"TinySlow",7,8,6}
};
unsigned mtPresetCount() { return sizeof presets / sizeof presets[0]; }
const char* mtPresetName(unsigned p) { return p < mtPresetCount() ? presets[p].name : "Custom"; }
void applyMtPreset(RadioSettings& r, unsigned p) {
    if (p < mtPresetCount()) {
        r.bwIndex = presets[p].bw; r.sf = presets[p].sf; r.cr = presets[p].cr;
    }
}
bool validRadio(const RadioSettings& r) {
    // SX1262 representational limits only. The user must select a legal local frequency.
    return r.khz >= 150000 && r.khz <= 960000 && r.bwIndex < sizeof bandwidths / sizeof *bandwidths &&
           r.sf >= 5 && r.sf <= 12 && r.cr >= 5 && r.cr <= 8;
}
Modem modem(const RadioSettings& r) {
    return {r.khz / 1000.f, bandwidths[r.bwIndex], r.sf, r.cr, r.sync};
}
}
