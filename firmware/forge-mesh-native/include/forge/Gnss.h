#pragma once
#include "forge/Dashboard.h"
#include <cstddef>
namespace forge {
struct GnssStatus {
    uint32_t bytes=0, sentences=0, lastSentence=0;
    int satellitesUsed=-1, satellitesVisible=-1, fixQuality=-1;
    char lastType[6]="-----";
    bool hasSentence=false;
};
// Feed UART bytes without blocking. Only checksum-valid NMEA updates status.
class GnssParser {
    char line[160]{};
    size_t used=0;
public:
    GnssStatus status{};
    void reset();
    bool feed(char c,uint32_t now,Position& position);
    const char* sentence() const { return line; }
};
bool validNmea(const char* line);
bool parseGga(const char* line,Position& position,uint32_t now,int& quality,int& satellites);
}
