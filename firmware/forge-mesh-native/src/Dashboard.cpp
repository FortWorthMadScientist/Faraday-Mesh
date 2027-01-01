#include "forge/Dashboard.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace forge {
void Dashboard::record(Network n, float rssi, float snr, uint32_t now) {
    if (std::isfinite(rssi) && std::isfinite(snr))
        samples[index(n)] = {rssi, snr, now, true};
}
Action hit(Page page, int x, int y) {
    if (x < 0 || x >= 320 || y < 0 || y >= 240) return Action::None;
    if (page == Page::Dashboard) {
        if (y >= 42 && y < 140 && x >= 8 && x < 312) {
            if (x < 157) return Action::Core;
            if (x >= 163) return Action::Tastic;
        }
        if (y >= 146 && y < 185 && x >= 8 && x < 312) return Action::Gps;
        if (y >= 199 && y < 236) {
            if (x >= 8 && x < 153) return Action::Settings;
            if (x >= 167 && x < 312) return Action::Scan;
        }
    } else if (page == Page::Chats && y >= 199) {
        if (x >= 8 && x < 104) return Action::Advertise;
        if (x >= 108 && x < 212) return Action::AddRoom;
        if (x >= 216 && x < 312) return Action::NetworkSettings;
    }
    return Action::None;
}
Quality rssiQuality(float v) {
    if (!std::isfinite(v)) return Quality::Unavailable;
    return v >= -100 ? Quality::Good : v >= -115 ? Quality::Marginal : Quality::Bad;
}
Quality snrQuality(float v, uint8_t sf) {
    if (!std::isfinite(v) || sf < 5 || sf > 12) return Quality::Unavailable;
    const float floor = -2.5f * (sf - 4);
    const float margin = v - floor;
    return margin >= 10.5f ? Quality::Good : margin >= 2.5f ? Quality::Marginal : Quality::Bad;
}
// Accept only complete checksummed RMC fixes. A void fix clears the position.
static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
static bool coordinate(const char* s, const char* hemi, bool lat, double& value) {
    if (!s || !*s || !hemi || strlen(hemi) != 1) return false;
    char* end = nullptr;
    double raw = strtod(s, &end);
    if (*end || !std::isfinite(raw) || raw < 0 || raw > 18000) return false;
    int degrees = int(raw / 100);
    double minutes = raw - degrees * 100;
    int max = lat ? 90 : 180;
    if (degrees > max || minutes >= 60 || (degrees == max && minutes != 0)) return false;
    char h = *hemi;
    if (lat ? (h != 'N' && h != 'S') : (h != 'E' && h != 'W')) return false;
    value = degrees + minutes / 60;
    if (h == 'S' || h == 'W') value = -value;
    return true;
}
bool parseRmc(const char* line, Position& out, uint32_t now) {
    if (!line || *line != '$') return false;
    const char* star = strchr(line, '*');
    if (!star || star - line > 100 || !star[1] || !star[2]) return false;
    int a = hex(star[1]), b = hex(star[2]);
    if (a < 0 || b < 0) return false;
    uint8_t sum = 0;
    for (const char* p = line + 1; p < star; ++p) sum ^= uint8_t(*p);
    if (sum != (a * 16 + b)) return false;
    char buf[102];
    size_t len = size_t(star - line - 1);
    memcpy(buf, line + 1, len); buf[len] = 0;
    char* fields[8]{};
    char* p = buf;
    for (unsigned i = 0; i < 7 && p; ++i) {
        fields[i] = p;
        char* comma = strchr(p, ',');
        if (comma) { *comma = 0; p = comma + 1; } else p = nullptr;
    }
    if (!fields[0] || strlen(fields[0]) != 5 || strcmp(fields[0] + 2, "RMC") ||
        !fields[2]) return false;
    if (!strcmp(fields[2], "V")) { out.valid = false; return true; }
    if (strcmp(fields[2], "A") || !fields[6]) return false;
    double lat, lon;
    if (!coordinate(fields[3], fields[4], true, lat) ||
        !coordinate(fields[5], fields[6], false, lon)) return false;
    out = {lat, lon, now, true};
    return true;
}
}
