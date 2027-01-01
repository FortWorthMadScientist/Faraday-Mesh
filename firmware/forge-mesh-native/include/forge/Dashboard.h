#pragma once
#include <cstdint>

namespace forge {
enum class Network : uint8_t { MeshCore, Meshtastic };
enum class Page : uint8_t { Dashboard, Chats, Settings, NetworkSettings, Edit, WifiSetup, Scan, WifiScan, RoomEntry, Room, ConfirmRemove, WifiJoin, MessageEntry, ChannelConfig, KeyEntry, ChannelType, KeyShare, ClockEntry, Advanced, Advertise, ProfileEntry, Pairing, Contacts, ContactDetail, ConfirmContact, GpsStatus };
enum class Quality : uint8_t { Unavailable, Good, Marginal, Bad };
struct Sample {
    float rssi = 0, snr = 0;
    uint32_t at = 0;
    bool valid = false;
};
struct Position {
    double lat = 0, lon = 0;
    uint32_t at = 0;
    bool valid = false;
};
struct Modem {
    float mhz, bandwidth;
    uint8_t sf, cr, sync;
};
inline unsigned index(Network n) { return n == Network::MeshCore ? 0 : 1; }
inline const char* name(Network n) { return n == Network::MeshCore ? "MeshCore" : "Meshtastic"; }
inline Network other(Network n) {
    return n == Network::MeshCore ? Network::Meshtastic : Network::MeshCore;
}
inline bool fresh(const Sample& s, uint32_t now) {
    return s.valid && uint32_t(now - s.at) < 60000u;
}
struct Dashboard {
    Network tuned = Network::MeshCore;
    Network selected = Network::MeshCore;
    Page page = Page::Dashboard;
    Sample samples[2]{};
    Position gps{};
    bool scanning = true; // user preference
    bool locked = false; // temporary chat selection
    uint32_t dwellStart = 0;
    void select(Network n) {
        selected = n;
        locked = true;
        page = Page::Chats;
    }
    void home() { page = Page::Dashboard; locked = false; }
    void record(Network n, float rssi, float snr, uint32_t now);
    bool shouldHop(uint32_t now) const {
        return scanning && !locked && (page == Page::Dashboard || page == Page::Scan) && uint32_t(now - dwellStart) >= 1000u;
    }
    void tunedTo(Network n, uint32_t now) { tuned = n; dwellStart = now; }
};
// Return a target only when the user taps a real button.
enum class Action : uint8_t { None, Core, Tastic, Settings, Home, NetworkSettings, Scan, Advertise, AddRoom, Gps };
Action hit(Page page, int x, int y);
Quality rssiQuality(float value);
Quality snrQuality(float value, uint8_t sf);
bool parseRmc(const char* line, Position& out, uint32_t now);
}
