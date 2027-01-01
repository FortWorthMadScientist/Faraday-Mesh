#include "forge/Dashboard.h"
#include "forge/Settings.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace forge;
static void sentence(const char* body, char* out, size_t size) {
    unsigned checksum = 0;
    for (const char* p = body; *p; ++p) checksum ^= static_cast<unsigned char>(*p);
    snprintf(out, size, "$%s*%02X", body, checksum);
}
int main() {
    Dashboard d;
    assert(!d.shouldHop(999) && d.shouldHop(1000));
    d.tunedTo(Network::Meshtastic, 1000);
    assert(!d.shouldHop(1999) && d.shouldHop(2000));
    d.record(Network::MeshCore, -95, 5, 100);
    assert(fresh(d.samples[0], 59999) && !fresh(d.samples[0], 60100));
    assert(!fresh(d.samples[1], 100));
    d.record(Network::Meshtastic, NAN, 1, 100);
    assert(!d.samples[1].valid);
    assert(hit(Page::Dashboard, 30, 60) == Action::Core);
    assert(hit(Page::Dashboard, 180, 60) == Action::Tastic);
    assert(hit(Page::Dashboard, 160, 60) == Action::None);
    assert(hit(Page::Dashboard, 100, 205) == Action::Settings);
    assert(hit(Page::Dashboard, 200, 205) == Action::Scan);
    d.select(Network::Meshtastic);
    assert(d.page == Page::Chats && d.scanning && d.locked && d.selected == Network::Meshtastic);
    assert(!d.shouldHop(5000));
    d.home(); assert(!d.locked && d.shouldHop(5000));
    d.scanning = false;
    d.select(Network::MeshCore); d.home(); assert(!d.shouldHop(9000));
    d.scanning = true; d.select(Network::MeshCore); d.home();
    assert(d.shouldHop(9000));
    RadioSettings r = radioDefaults[1];
    assert(validRadio(r));
    applyMtPreset(r, 0); assert(r.sf == 11 && r.cr == 5 && r.bwIndex == 3);
    applyMtPreset(r, 1); assert(r.sf == 12 && r.cr == 8 && r.bwIndex == 2);
    r.bwIndex = 10; assert(!validRadio(r));
    r = radioDefaults[0]; r.khz = 1; assert(!validRadio(r));
    assert(hit(Page::Scan, 200, 210) == Action::None);
    d.home(); d.page = Page::Scan; assert(d.shouldHop(5000));
    d.page = Page::Dashboard;
    assert(hit(Page::Chats, 40, 210) == Action::Advertise);
    assert(hit(Page::Chats, 160, 210) == Action::AddRoom);
    assert(rssiQuality(-95) == Quality::Good && rssiQuality(-120) == Quality::Bad);
    assert(snrQuality(-10, 10) == Quality::Marginal);
    char buf[128]; Position p;
    sentence("GPRMC,123519,A,4807.038,N,01131.000,E,0,0,010100,,,A", buf, sizeof buf);
    assert(parseRmc(buf, p, 42) && p.valid && p.at == 42);
    assert(std::abs(p.lat - 48.1173) < 0.00001 && std::abs(p.lon - 11.516667) < 0.00001);
    buf[3] ^= 1; assert(!parseRmc(buf, p, 50));
    sentence("GNRMC,123519,V,,,,,,,010100,,,N", buf, sizeof buf);
    assert(parseRmc(buf, p, 60) && !p.valid);
    sentence("GPRMC,123519,A,4867.038,N,01131.000,E", buf, sizeof buf);
    assert(!parseRmc(buf, p, 70));
    puts("Forge dashboard tests passed");
}
