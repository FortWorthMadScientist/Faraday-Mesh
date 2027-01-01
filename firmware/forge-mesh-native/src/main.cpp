#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <RadioLib.h>
#include "forge/Dashboard.h"
#include "forge/Gnss.h"
#include <Preferences.h>
#include "forge/Settings.h"
#include "forge/Device.h"
#include "forge/Rooms.h"
#include "forge/ChatArchive.h"
#include "forge/Protocol.h"
#include "forge/Advert.h"
#include "forge/Profiles.h"
#include "forge/Ble.h"
#include "forge/Contacts.h"
#include "forge/TDeckKeys.h"
#include <ctime>
#include <sys/time.h>
#include <esp_system.h>
#include "forge/TouchList.h"
#include "forge/BootSplash.h"
#include "forge/BufferedDisplay.h"
#include <esp_attr.h>

#ifndef FORGE_TOUCH_KEYBOARD
#define FORGE_TOUCH_KEYBOARD 0
#endif
#ifndef FORGE_TDECK_KEYS
#define FORGE_TDECK_KEYS 0
#endif

using namespace forge;
namespace {
constexpr int Power = 10, DisplayCs = 12, DisplayDc = 11;
constexpr int Sck = 40, Miso = 38, Mosi = 41, RadioCs = 9;
constexpr int TouchSda = 18, TouchScl = 8;
constexpr uint16_t Bg = 0x1082, Panel = 0x2104, Edge = 0x4208,
    Orange = 0xFC40, White = 0xFFFF, Muted = 0xAD55, Green = 0x574E,
    Yellow = 0xFEC0, Red = 0x80A4;
Adafruit_ST7789 lcd(&SPI, DisplayCs, DisplayDc, -1);
BufferedDisplay screen;
SX1262 radio = new Module(RadioCs, 45, 17, 13);
Dashboard ui;
DeviceSettings device;
Profile profiles[2] = {profileDefaults[0], profileDefaults[1]};
ContactBook contacts;
unsigned contactIndex=0;
RadioSettings radios[2] = {radioDefaults[0], radioDefaults[1]};
bool radioReady = false, receiving = false, down = false, sleeping = false;
bool cardDirty[2] = {false, false}, gpsDirty = false, saveError = false;
uint8_t touchAddr = 0;
RoomList rooms[2];
enum class ChannelFlow { Room, CreatePrivate, JoinPrivate, JoinTag };
ChannelFlow channelFlow = ChannelFlow::Room;
char pendingName[RoomNameSize]{};
RoomChat activeChat;
ChannelKey channelKeys[2][MaxRooms];
bool keyReady[2][MaxRooms]{};
bool transmitting = false, txNoticeDirty = false, txIsAdvert = false;
Network txNetwork = Network::MeshCore;
char txRoom[RoomNameSize]{}, txText[MessageSize]{}, txNotice[48]{};
uint32_t txStarted = 0;
uint32_t txLimit = 20000;
unsigned roomIndex = 0;
int scrollY = 0, touchX = 0, touchY = 0, dragY = 0, dragScroll = 0;
bool dragging = false, touchConsumed = false, roomEntry = false;
uint32_t lastDragDraw = 0, hops = 0, frames = 0;
int16_t radioError = 0;
bool scanHolding = false;
uint32_t holdAt = 0;
int lastWifiCount = -3;
JoinState lastJoinState = JoinState::Idle;
float channelRssi[2] = {0, 0};
uint32_t channelAt[2] = {0, 0};
uint32_t lastPoll = 0, lastInteraction = 0, lastRefresh = 0;
GnssParser gnss;
constexpr int GpsRx=44, GpsTx=43; // ESP32 UART RX/TX, T-Deck Plus
constexpr uint32_t gpsRates[]={38400,9600};
unsigned gpsMode=0, gpsRateIndex=0; // 0 auto, 1 9600, 2 38400
uint32_t gpsRateStart=0;
enum class Item : uint8_t {
    Brightness, Timeout, Sound, Volume, Wifi, WifiSetup, WifiScan, Bluetooth, Scan,
    Preset, Frequency, Bandwidth, Sf, Cr, Sync, Clock, Advanced, Power, Boost, RxReset, Preamble, HopLimit, NodeName, ShortName, TxEnabled, ShareLocation, Pairing, ContactList, AutoAdd, ContactHops
};
constexpr Item deviceItems[] = {Item::Brightness, Item::Timeout, Item::Sound, Item::Volume,
                                 Item::Wifi, Item::WifiScan, Item::WifiSetup, Item::Bluetooth, Item::Scan, Item::Clock, Item::Pairing};
constexpr Item coreItems[] = {Item::Frequency, Item::Bandwidth, Item::Sf, Item::Cr, Item::Sync, Item::NodeName, Item::TxEnabled, Item::ShareLocation, Item::ContactList, Item::Advanced};
constexpr Item mtItems[] = {Item::Preset, Item::Frequency, Item::Bandwidth, Item::Sf, Item::Cr, Item::Sync, Item::NodeName, Item::ShortName, Item::TxEnabled, Item::Advanced};
constexpr Item coreAdvanced[] = {Item::Power, Item::Preamble, Item::Boost, Item::RxReset, Item::AutoAdd, Item::ContactHops};
constexpr Item mtAdvanced[] = {Item::Power, Item::Preamble, Item::Boost, Item::RxReset, Item::HopLimit};
Item editing = Item::Brightness;
Page editBack = Page::Settings;
int32_t editValue = 0;
unsigned stepIndex = 0;
bool keyboardPassword = false, keyboardUpper = false, keyboardSymbols = false;
char wifiSsid[33]{}, entry[MessageSize]{}, lastWifi[24]{};
GFXcanvas16* cardCanvas = nullptr;
GFXcanvas16* rowCanvas = nullptr;
GFXcanvas16* fieldCanvas = nullptr;
BootSplash bootSplash;
// Retained across software/watchdog resets. A reset during playback skips
// animation on the next boot, so the dashboard remains reachable.
RTC_NOINIT_ATTR uint32_t splashInProgress;
constexpr uint32_t SplashMarker=0x46535031u;

bool touchRead(uint16_t reg, uint8_t* data, uint8_t len) {
    Wire.beginTransmission(touchAddr);
    Wire.write(uint8_t(reg >> 8)); Wire.write(uint8_t(reg));
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(int(touchAddr), int(len)) != len) return false;
    for (unsigned i = 0; i < len; ++i) data[i] = Wire.read();
    return true;
}
int touchPoint(int& x, int& y) {
    uint8_t status = 0, p[4];
    if (!touchAddr || !touchRead(0x814E, &status, 1) || !(status & 0x80)) return -1;
    bool ok = (status & 0x0F) && touchRead(0x8150, p, 4);
    Wire.beginTransmission(touchAddr);
    Wire.write(0x81); Wire.write(0x4E); Wire.write(0); Wire.endTransmission();
    if (!ok) return 0;
    x = p[2] | (p[3] << 8);
    y = 239 - (p[0] | (p[1] << 8));
    return x >= 0 && x < 320 && y >= 0 && y < 240 ? 1 : 0;
}
const GFXfont* fontFor(int size) {
    return size >= 2 ? &FreeSansBold12pt7b : size == 0 ? &FreeSansBold9pt7b : &FreeSans9pt7b;
}
int textWidth(Adafruit_GFX& g, const char* s, int size = 1) {
    g.setFont(fontFor(size)); g.setTextSize(1);
    int16_t x, y; uint16_t w, h;
    g.getTextBounds(s, 0, 0, &x, &y, &w, &h);
    return w;
}
void gfxText(Adafruit_GFX& g, int x, int y, const char* s, uint16_t color, int size = 1) {
    g.setTextWrap(false);
    g.setFont(fontFor(size)); g.setTextSize(1); g.setTextColor(color);
    int16_t bx, by; uint16_t w, h;
    g.getTextBounds(s, 0, 0, &bx, &by, &w, &h);
    g.setCursor(x - bx, y - by); g.print(s);
}
void textAt(int x, int y, const char* s, uint16_t color, int size = 1) {
    gfxText(screen, x, y, s, color, size);
}
void box(int x, int y, int w, int h, uint16_t fill = Panel, uint16_t border = Edge) {
    screen.fillRoundRect(x, y, w, h, 5, fill);
    screen.drawRoundRect(x, y, w, h, 5, border);
}
void button(int x, int y, int w, int h, const char* label) {
    box(x, y, w, h, Panel, Orange);
    int size = 0, len = textWidth(screen, label, size);
    if (len > w - 8) { size = 1; len = textWidth(screen, label, size); }
    if (len > w - 8) {
        screen.setFont(nullptr); screen.setTextSize(1); screen.setTextColor(White);
        int width = int(strlen(label)) * 6;
        screen.setCursor(x + (w - width) / 2, y + (h - 8) / 2); screen.print(label); return;
    }
    textAt(x + (w - len) / 2, y + (h - (size == 0 ? 13 : 15)) / 2, label, White, size);
}
constexpr uint16_t rgb565(unsigned r, unsigned g, unsigned b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
constexpr uint16_t SignalGood = rgb565(0x58, 0xe6, 0x95);
constexpr uint16_t SignalMarginal = rgb565(0xf5, 0xd3, 0x5e);
constexpr uint16_t SignalBad = rgb565(0x85, 0x1c, 0x25);
constexpr uint16_t SignalBadBg = rgb565(0xff, 0xd5, 0xd5);
uint16_t qualityColor(Quality q) {
    return q == Quality::Good ? SignalGood : q == Quality::Marginal ? SignalMarginal :
           q == Quality::Bad ? SignalBad : Muted;
}
void renderCard(Adafruit_GFX& g, int x, int y, Network n, uint32_t now) {
    const Sample& s = ui.samples[index(n)];
    g.fillRoundRect(x, y, 148, 98, 5, Panel);
    g.drawRoundRect(x, y, 148, 98, 5, Edge);
    auto label = [&](int dx, int dy, const char* value, uint16_t color, int size = 1) {
        gfxText(g, x + dx, y + dy, value, color, size);
    };
    auto meter = [&](int dy, const char* value, Quality q) {
        if (q == Quality::Bad)
            g.fillRoundRect(x + 5, y + dy - 2, 138, 17, 3, SignalBadBg);
        label(8, dy, value, qualityColor(q), 0);
    };
    label(7, 7, name(n), Orange, 2);
    char line[32];
    if (fresh(s, now)) {
        snprintf(line, sizeof line, "RSSI %.0f dBm", double(s.rssi));
        meter(28, line, rssiQuality(s.rssi));
        snprintf(line, sizeof line, "SNR  %+.1f dB", double(s.snr));
        meter(45, line, snrQuality(s.snr, radios[index(n)].sf));
        label(7, 62, "Recent RF frame", Muted);
    } else {
        unsigned i = index(n);
        if (channelAt[i] && uint32_t(now - channelAt[i]) < 10000u) {
            snprintf(line, sizeof line, "Ch RSSI %.0f", double(channelRssi[i]));
            meter(28, line, rssiQuality(channelRssi[i]));
        } else label(7, 28, "RSSI -- dBm", Muted);
        label(7, 45, "SNR  -- dB", Muted);
        label(7, 62, "No recent frame", Muted);
    }
    label(7, 79, "Tap for chats", White);
}
void card(Network n, int x, uint32_t now) {
    if (cardCanvas && cardCanvas->getBuffer()) {
        renderCard(*cardCanvas, 0, 0, n, now);
        screen.drawRGBBitmap(x, 42, cardCanvas->getBuffer(), 148, 98);
    } else renderCard(screen, x, 42, n, now);
    screen.present();
}
void gpsCard(uint32_t now) {
    box(8,146,304,28);
    char loc[50];
    if (ui.gps.valid && uint32_t(now-ui.gps.at)<15000u)
        snprintf(loc,sizeof loc,"%.5f, %.5f",ui.gps.lat,ui.gps.lon);
    else snprintf(loc,sizeof loc,"%s", !gnss.status.bytes?"No UART data / tap":
                  !gnss.status.hasSentence?"Checking UART / tap":"No fix / tap for status");
    // Both labels share the same baseline.
    textAt(15,151,"GPS",Orange,0);
    textAt(60,151,loc,White,0);
    screen.present();
}
void header(const char* title) {
    screen.fillScreen(Bg);
    textAt(8, 2, "FORGE MESH", Orange, 2);
    textAt(8, 25, title, Muted, 0);
}
void homeFooter() { button(8, 199, 96, 37, "Home"); }
void tripleFooter(const char* middle, const char* right) {
    homeFooter(); button(112, 199, 96, 37, middle); button(216, 199, 96, 37, right);
}
const char* itemName(Item i) {
    switch (i) {
    case Item::Brightness: return "Screen brightness";
    case Item::Timeout: return "Screen timeout";
    case Item::Sound: return "Audio";
    case Item::Volume: return "Audio volume";
    case Item::Wifi: return "Wi-Fi";
    case Item::WifiSetup: return "Enter Wi-Fi manually";
    case Item::WifiScan: return "Find Wi-Fi networks";
    case Item::Bluetooth: return "Bluetooth controller";
    case Item::Scan: return "Automatic scanning";
    case Item::Preset: return "Modem preset";
    case Item::Frequency: return "Frequency";
    case Item::Bandwidth: return "Bandwidth";
    case Item::Sf: return "Spreading factor";
    case Item::Cr: return "Coding rate";
    case Item::Sync: return "Sync word";
    case Item::Clock: return "Clock / UTC";
    case Item::Advanced: return "Advanced radio";
    case Item::Power: return "TX power";
    case Item::Preamble: return "Preamble length";
    case Item::Boost: return "RX boosted gain";
    case Item::RxReset: return "Reset RX gain";
    case Item::HopLimit: return "Hop limit";
    case Item::NodeName: return "Node name";
    case Item::ShortName: return "Short name";
    case Item::TxEnabled: return "Transmit enabled";
    case Item::ShareLocation: return "Share GPS location";
    case Item::Pairing: return "Bluetooth pairing PIN";
    case Item::ContactList: return "Discovered contacts";
    case Item::AutoAdd: return "Auto-add contacts";
    case Item::ContactHops: return "Contact hop limit";
    }
    return "";
}
unsigned presetIndex() {
    const auto& r = radios[1];
    for (unsigned i = 0; i < mtPresetCount(); ++i) {
        RadioSettings p = r; applyMtPreset(p, i);
        if (p.bwIndex == r.bwIndex && p.sf == r.sf && p.cr == r.cr) return i;
    }
    return mtPresetCount();
}
int32_t itemValue(Item i) {
    const auto& r = radios[index(ui.selected)];
    switch (i) {
    case Item::Brightness: return device.brightness;
    case Item::Timeout: return device.timeout;
    case Item::Volume: return device.volume;
    case Item::Preset: return presetIndex();
    case Item::Frequency: return r.khz;
    case Item::Bandwidth: return r.bwIndex;
    case Item::Sf: return r.sf;
    case Item::Cr: return r.cr;
    case Item::Sync: return r.sync;
    case Item::Power: return device.txPower[index(ui.selected)];
    case Item::Preamble: return device.preamble[index(ui.selected)];
    case Item::HopLimit: return device.mtHops;
    case Item::ContactHops: return contacts.maxHops;
    default: return 0;
    }
}
void valueText(Item i, int32_t v, char* b, size_t size) {
    switch (i) {
    case Item::Brightness: case Item::Volume: snprintf(b, size, "%ld%%", (long)v); break;
    case Item::Timeout: if (!v) snprintf(b, size, "Never"); else snprintf(b, size, "%ld s", (long)v); break;
    case Item::Preset: snprintf(b, size, "%s", mtPresetName(v)); break;
    case Item::Frequency: snprintf(b, size, "%ld.%03ld MHz", (long)(v / 1000), (long)(v % 1000)); break;
    case Item::Bandwidth: snprintf(b, size, "%.2f kHz", bandwidths[v]); break;
    case Item::Sf: snprintf(b, size, "SF%ld", (long)v); break;
    case Item::Cr: snprintf(b, size, "4/%ld", (long)v); break;
    case Item::Sync: snprintf(b, size, "0x%02lX", (long)v); break;
    case Item::Sound: snprintf(b, size, "%s", device.sound ? "On" : "Off"); break;
    case Item::Wifi: snprintf(b, size, "%s", wifiState()); break;
    case Item::WifiSetup: snprintf(b, size, "Open"); break;
    case Item::WifiScan: snprintf(b, size, "Scan"); break;
    case Item::Bluetooth: snprintf(b, size, "%s", bluetoothOn() ? "On" : "Off"); break;
    case Item::Scan: snprintf(b, size, "%s", device.scan ? "On" : "Off"); break;
    case Item::Power: snprintf(b, size, "%ld dBm", (long)v); break;
    case Item::Preamble: case Item::HopLimit: snprintf(b, size, "%ld", (long)v); break;
    case Item::Boost: snprintf(b, size, "%s", device.rxBoost[index(ui.selected)] ? "On" : "Off"); break;
    case Item::AutoAdd: snprintf(b,size,"%s",(contacts.autoAdd&0x1e)?"On":"Off"); break;
    case Item::ContactHops: if (!v) snprintf(b,size,"Any"); else snprintf(b,size,"%ld",(long)v); break;
    case Item::ContactList: snprintf(b,size,"%u",contacts.count); break;
    case Item::Clock: case Item::Advanced: case Item::RxReset: case Item::Pairing: snprintf(b, size, "Open"); break;
    case Item::NodeName: snprintf(b,size,"%s",profiles[index(ui.selected)].name); break;
    case Item::ShortName: snprintf(b,size,"%s",profiles[1].shortName); break;
    case Item::TxEnabled: snprintf(b,size,"%s",profiles[index(ui.selected)].txEnabled?"On":"Off"); break;
    case Item::ShareLocation: snprintf(b,size,"%s",profiles[0].shareLocation?"On":"Off"); break;
    }
}
const Item* menuItems(unsigned& count) {
    if (ui.page == Page::Advanced) {
        if (ui.selected == Network::MeshCore) { count = sizeof coreAdvanced / sizeof *coreAdvanced; return coreAdvanced; }
        count = sizeof mtAdvanced / sizeof *mtAdvanced; return mtAdvanced;
    }
    if (ui.page == Page::Settings) { count = sizeof deviceItems / sizeof *deviceItems; return deviceItems; }
    if (ui.selected == Network::MeshCore) { count = sizeof coreItems / sizeof *coreItems; return coreItems; }
    count = sizeof mtItems / sizeof *mtItems; return mtItems;
}
unsigned listCount() {
    if (ui.page == Page::Chats) return rooms[index(ui.selected)].count;
    if (ui.page == Page::Contacts) return contacts.count;
    if (ui.page == Page::WifiScan) { int n = wifiScanCount(); return n > 0 ? unsigned(n) : 0; }
    unsigned count; menuItems(count); return count;
}
int maxScroll(unsigned count) {
    return listMaxScroll(count);
}
bool hasList() {
    return ui.page == Page::Settings || ui.page == Page::NetworkSettings ||
           ui.page == Page::Chats || ui.page == Page::WifiScan || ui.page == Page::Advanced || ui.page == Page::Contacts;
}
void rowText(Adafruit_GFX& g, const char* title, const char* value, int x = 0, int y = 0) {
    g.fillRect(x, y, 304, RowHeight, Bg); g.fillRoundRect(x, y + 1, 304, 36, 5, Panel);
    g.drawRoundRect(x, y + 1, 304, 36, 5, Edge);
    int valueWidth = textWidth(g, value, 0);
    int available = 282 - (valueWidth ? valueWidth + 10 : 0);
    char clipped[48]; snprintf(clipped, sizeof clipped, "%s", title);
    while (strlen(clipped) && textWidth(g, clipped) > available) clipped[strlen(clipped) - 1] = 0;
    gfxText(g, x + 8, y + 10, clipped, White);
    if (valueWidth) gfxText(g, x + 296 - valueWidth, y + 10, value, Orange, 0);
}
void drawList() {
    unsigned count = listCount();
    scrollY = constrain(scrollY, 0, maxScroll(count));
    screen.fillRect(314, ListTop, 6, ListBottom - ListTop, Bg);
    int end = ListTop + int(count) * RowHeight - scrollY;
    if (end < ListBottom) screen.fillRect(8, end > ListTop ? end : ListTop, 304,
                                           ListBottom - (end > ListTop ? end : ListTop), Bg);
    if (!count) {
        const char* empty = ui.page == Page::Chats ? "No rooms yet. Tap Add room." :
            ui.page == Page::WifiScan ? (wifiScanCount() == -1 ? "Scanning for Wi-Fi..." :
            wifiScanCount() == -2 ? "Wi-Fi scan failed. Tap Retry." : "No networks found.") : "";
        textAt(16, 58, empty, Muted);
        screen.present();
        return;
    }
    unsigned first = unsigned(scrollY / RowHeight);
    for (unsigned i = first; i < count; ++i) {
        int y = ListTop + int(i) * RowHeight - scrollY;
        if (y >= ListBottom) break;
        const char* title = ""; char value[32]{}, ssid[33]{};
        if (ui.page == Page::Chats) title = rooms[index(ui.selected)].names[i];
        else if (ui.page == Page::Contacts) title=contacts.items[i].name;
        else if (ui.page == Page::WifiScan) {
            if (!wifiScanSsid(i, ssid)) snprintf(ssid, sizeof ssid, "(hidden)");
            title = ssid;
        } else {
            unsigned ignored; const Item* items = menuItems(ignored);
            title = itemName(items[i]); valueText(items[i], itemValue(items[i]), value, sizeof value);
        }
        if (!rowCanvas || !rowCanvas->getBuffer()) {
            if (y >= ListTop && y + RowHeight <= ListBottom) rowText(screen, title, value, 8, y);
            continue;
        }
        rowText(*rowCanvas, title, value);
        int from = y < ListTop ? ListTop : y;
        int to = y + RowHeight > ListBottom ? ListBottom : y + RowHeight;
        if (to > from) screen.drawRGBBitmap(8, from, rowCanvas->getBuffer() + (from - y) * 304, 304, to - from);
    }
    if (maxScroll(count)) {
        int bar = (ListBottom - ListTop) * (ListBottom - ListTop) / (int(count) * RowHeight);
        if (bar < 12) bar = 12;
        int pos = ListTop + (ListBottom - ListTop - bar) * scrollY / maxScroll(count);
        screen.fillRoundRect(315, pos, 4, bar, 2, Orange);
    }
    screen.present();
}
void drawMenu() {
    bool dev = ui.page == Page::Settings;
    char title[32]; snprintf(title, sizeof title, "%s settings", name(ui.selected));
    header(dev ? "Device settings" : ui.page == Page::Advanced ? "Advanced radio" : title);
    if (dev) snprintf(lastWifi, sizeof lastWifi, "%s", wifiState());
    drawList();
    if (ui.page == Page::Advanced) button(8, 199, 145, 37, "Back");
    else homeFooter();
    if (saveError) textAt(112, 210, "Action failed", Red, 0);
}
int32_t step() {
    if (editing == Item::Frequency) { const int32_t s[] = {1, 25, 1000}; return s[stepIndex % 3]; }
    if (editing == Item::Sync) return stepIndex % 2 ? 16 : 1;
    if (editing == Item::Timeout) return 15;
    if (editing == Item::Brightness || editing == Item::Volume) return 10;
    return 1;
}
void drawEditor() {
    header(itemName(editing));
    char b[40]; valueText(editing, editValue, b, sizeof b);
    textAt(16, 57, b, Orange, 2);
    button(12, 101, 84, 47, "-");
    button(112, 101, 96, 47, "+");
    // A dedicated increment button keeps frequency editing practical.
    button(224, 101, 84, 47, "Step");
    if (editing == Item::Frequency || editing == Item::Sync) {
        snprintf(b, sizeof b, "Step: %ld %s", (long)step(), editing == Item::Frequency ? "kHz" : "hex units");
        textAt(16, 160, b, Muted);
    }
    if (editing == Item::Volume) button(112, 155, 196, 32, "Test tone");
    button(8, 199, 145, 37, "Cancel"); button(167, 199, 145, 37, "Save");
}
const char* keyRow(int row) {
    static const char* lower[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static const char* upper[] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    static const char* symbols[] = {"1234567890", "!@#$%^&*(", ")-_+=/:"};
    static const char* extra[] = {".,;?[]{}<>", "'\"\\|`~", " -_+=/"};
    return keyboardSymbols ? (keyboardUpper ? extra[row] : symbols[row]) :
           keyboardUpper ? upper[row] : lower[row];
}
const char* keyboardRow(int row) {
    return row == 0 ? "1234567890" : keyRow(row - 1);
}
// Repaint only the input field as one opaque bitmap. The rest of the
// screen stays visible while the physical keyboard is being used.
void redrawEntry() {
    int y=42, h=23, ty=4, size=1;
    uint16_t border=Edge;
    bool mask=false;
    if (ui.page==Page::Room) { y=159; h=34; ty=9; size=0; border=Orange; }
    else if (ui.page==Page::ProfileEntry) { y=50; h=50; ty=14; }
    else if (ui.page==Page::ClockEntry) { y=112; h=38; ty=9; }
    else if (ui.page==Page::WifiSetup || ui.page==Page::RoomEntry ||
             ui.page==Page::MessageEntry || ui.page==Page::KeyEntry) {
        mask=(keyboardPassword && !roomEntry && ui.page!=Page::MessageEntry) || ui.page==Page::KeyEntry;
    } else return;
    char value[MessageSize]{};
    if (mask) {
        size_t n=strlen(entry); if (n>26) n=26;
        memset(value,'*',n);
    } else copyChatText(value,sizeof value,entry,true);
    while (strlen(value) && textWidth(screen,value,size)>284)
        memmove(value,value+1,strlen(value));
    const char* label=ui.page==Page::Room && !*value ? "Type message here..." : value;
    uint16_t color=ui.page==Page::Room && !*value ? Muted : White;
    if (fieldCanvas && fieldCanvas->getBuffer()) {
        fieldCanvas->fillScreen(Bg);
        fieldCanvas->fillRoundRect(0,0,304,h,5,Panel);
        fieldCanvas->drawRoundRect(0,0,304,h,5,border);
        gfxText(*fieldCanvas,6,ty,label,color,size);
        screen.drawRGBBitmap(8,y,fieldCanvas->getBuffer(),304,h);
    } else {
        box(8,y,304,h,Panel,border);
        textAt(14,y+ty,label,color,size);
    }
    screen.present();
}
void drawKeyboard() {
    header(ui.page == Page::KeyEntry ? "Channel key / hex or Base64" : ui.page == Page::MessageEntry ? "Send channel message" :
           roomEntry && channelFlow == ChannelFlow::JoinTag ? "Join hashtag channel" :
           roomEntry ? "Channel name" : keyboardPassword ? "Wi-Fi password" : "Wi-Fi network name");
    box(8, 42, 304, 23);
    char masked[MessageSize]{};
    if ((keyboardPassword && !roomEntry && ui.page != Page::MessageEntry) || ui.page == Page::KeyEntry) {
        size_t n = strlen(entry); if (n > 26) n = 26;
        memset(masked, '*', n);
    } else snprintf(masked, sizeof masked, "%s", entry);
    // Keep the tail visible for wide names.
    while (strlen(masked) && textWidth(screen, masked) > 285) memmove(masked, masked + 1, strlen(masked));
    textAt(14, 46, masked, White);
    #if FORGE_TOUCH_KEYBOARD
    for (int r = 0; r < 4; ++r) {
        const char* keys = keyboardRow(r);
        for (unsigned c = 0; c < strlen(keys); ++c) {
            char b[2] = {keys[c], 0};
            button(2 + c * 31, 68 + r * 24, 29, 22, b);
        }
    }
    button(2, 165, 61, 30, "Shift"); button(66, 165, 61, 30, "Symbols");
    button(130, 165, 61, 30, "Space"); button(194, 165, 61, 30, "Del");
    button(258, 165, 60, 30, ui.page == Page::MessageEntry ? "Send" : "Done");
    #else
    textAt(16, 83, "Use T-Deck keyboard", Muted);
    textAt(16, 110, "Enter to confirm", Muted);
    button(167, 199, 145, 37, ui.page == Page::MessageEntry ? "Send" : "Done");
    #endif
    button(8, 199, 100, 37, "Cancel");
    if (saveError) textAt(116, 210, "Check text / storage", Red, 0);
}
void defaultChannelKey(ChannelKey& key) {
    static const uint8_t publicKey[16] = {0xd4,0xf1,0xbb,0x3a,0x20,0x29,0x07,0x59,
        0xf0,0xbc,0xff,0xab,0xcf,0x4e,0x69,0x01};
    key = {}; key.len = 16; memcpy(key.bytes, publicKey, 16);
}
bool corePublicKey(ChannelKey& key) {
    return parseChannelKey("izOH6cXN6mrJ5e26oRXNcg==", key);
}
const char* currentRoom() {
    auto& list = rooms[index(ui.selected)];
    return roomIndex < list.count ? list.names[roomIndex] : "";
}
void drawChannelConfig() {
    header("Channel settings");
    textAt(12, 48, currentRoom(), Orange, 0);
    textAt(12, 73, keyReady[index(ui.selected)][roomIndex] ? "Key configured" : "Key required", Muted);
    textAt(12, 98, ui.selected == Network::MeshCore ? "Channel key options" : "Name must match channel exactly.", Muted);
    button(8, 130, 145, 37, "Enter key");
    button(167, 130, 145, 37, ui.selected == Network::MeshCore ? "Show key" : "Public key");
    if (ui.selected == Network::MeshCore && currentRoom()[0] == '#')
        button(112, 170, 200, 25, "Derive # key");
    button(8, 199, 96, 37, "Back");
    button(216, 199, 96, 37, "Remove");
    if (saveError) textAt(112, 210, "Save failed", Red, 0);
}
void drawChannelType() {
    header("MeshCore / add channel");
    button(8, 48, 145, 55, "Create private");
    button(167, 48, 145, 55, "Join private");
    button(8, 115, 145, 55, "Join #channel");
    button(167, 115, 145, 55, "Join Public");
    button(8, 199, 96, 37, "Back");
    if (saveError) textAt(112, 210, "Channel save failed", Red, 0);
}
void drawKeyShare() {
    header("Channel key / private");
    textAt(12, 48, currentRoom(), Orange, 0);
    const ChannelKey& key = channelKeys[index(ui.selected)][roomIndex];
    char hex[65]{};
    for (unsigned i = 0; i < key.len; ++i) snprintf(hex + 2*i, 3, "%02x", key.bytes[i]);
    char first[33]{}, second[33]{};
    memcpy(first, hex, 16); memcpy(second, hex + 16, 16);
    textAt(12, 78, first, White, 0);
    textAt(12, 101, second, White, 0);
    if (key.len > 16) {
        char tail[17]{}; memcpy(tail, hex + 32, 16); textAt(12, 124, tail, White, 0);
        memcpy(tail, hex + 48, 16); textAt(12, 147, tail, White, 0);
    }
    textAt(12, 172, "Share securely with members only.", Muted, 0);
    button(8, 199, 96, 37, "Back");
}
void drawRoom() {
    header(ui.selected==Network::MeshCore?"MeshCore / channel chat":"Meshtastic / channel chat");
    textAt(12,45,currentRoom(),Orange,0);
    if (!activeChat.count) textAt(12,68,"No messages yet.",Muted,0);
    for (unsigned i=0;i<activeChat.count && i<MaxMessages;++i) {
        char line[MessageSize]; copyChatText(line,sizeof line,activeChat.messages[i],true);
        while (strlen(line) && textWidth(screen,line,0)>290) line[strlen(line)-1]=0;
        textAt(12,66+int(i)*18,line,White,0);
    }
    if (txNotice[0]) {
        char notice[48]; snprintf(notice,sizeof notice,"%s",txNotice);
        while (strlen(notice) && textWidth(screen,notice,0)>294) notice[strlen(notice)-1]=0;
        textAt(12,140,notice,Yellow,0);
    }
    box(8,159,304,34,Panel,Orange);
    char tail[MessageSize]; copyChatText(tail,sizeof tail,entry,true);
    while (strlen(tail) && textWidth(screen,tail,0)>284) memmove(tail,tail+1,strlen(tail));
    textAt(14,168,*tail?tail:"Type message here...",*tail?White:Muted,0);
    button(8,199,96,37,"Back"); button(112,199,96,37,"Send"); button(216,199,96,37,"Channel");
}
void drawScanStatus(uint32_t now) {
    char line[48];
    const char* state = !radioReady ? "Radio not initialized" : !receiving ? "RX stopped" :
                        scanHolding ? "Receiving frame" : device.scan ? "Auto scan running" : "Scan paused";
    const char* labels[4] = {state, line, nullptr, nullptr};
    if (receiving && channelAt[index(ui.tuned)])
        snprintf(line, sizeof line, "%s channel: %.0f dBm", name(ui.tuned), double(channelRssi[index(ui.tuned)]));
    else snprintf(line, sizeof line, "Profile: %s", name(ui.tuned));
    char stats[48], error[48];
    snprintf(stats, sizeof stats, "Retunes %lu   Frames %lu", (unsigned long)hops, (unsigned long)frames);
    snprintf(error, sizeof error, "Radio status: %d", int(radioError));
    labels[2] = stats; labels[3] = error;
    for (unsigned i = 0; i < 4; ++i) {
        if (rowCanvas && rowCanvas->getBuffer()) {
            rowText(*rowCanvas, labels[i], "");
            screen.drawRGBBitmap(8, ListTop + i * RowHeight, rowCanvas->getBuffer(), 304, 36);
        } else rowText(screen, labels[i], "", 8, ListTop + i * RowHeight);
    }
    (void)now;
    screen.present();
}
void draw(uint32_t now) {
    if (bootSplash.active()) return;
    screen.beginFrame();
    if (ui.page == Page::Dashboard) {
        header(bleConnected() ? "Dashboard / BLE connected" :
               device.scan ? (bleEnabled()?"Auto scan / BLE ready":"Dashboard / auto scan") : "Dashboard / scan off");
        card(Network::MeshCore, 8, now); card(Network::Meshtastic, 164, now); gpsCard(now);
        button(8, 199, 145, 37, "Settings");
        button(167, 199, 145, 37, "Radio scan");
        if (!radioReady || !receiving) textAt(8, 183, "Radio unavailable", Muted, 0);
    } else if (ui.page == Page::GpsStatus) {
        header("GPS / receiver status");
        char b[80]; const auto& g=gnss.status;
        bool live=g.hasSentence && uint32_t(now-g.lastSentence)<12000;
        textAt(12,47,ui.gps.valid?"Position fix":live?"NMEA active / no fix":g.bytes?"No valid NMEA":"No UART data",Orange,0);
        snprintf(b,sizeof b,"UART %lu baud / %s",(unsigned long)gpsRates[gpsRateIndex],gpsMode?"manual":"auto");
        textAt(12,70,b,White,0);
        snprintf(b,sizeof b,"Satellites used: %d  visible: %d",g.satellitesUsed,g.satellitesVisible);
        textAt(12,91,b,White,0);
        snprintf(b,sizeof b,"Bytes: %lu  valid: %lu",(unsigned long)g.bytes,(unsigned long)g.sentences);
        textAt(12,112,b,Muted,0);
        snprintf(b,sizeof b,"Last: %s  quality: %d",g.lastType,g.fixQuality);
        textAt(12,133,b,Muted,0);
        button(8,164,96,29,"Auto"); button(112,164,96,29,"9600"); button(216,164,96,29,"38400");
        button(8,199,145,37,"Back"); button(167,199,145,37,"Retry");
    } else if (ui.page == Page::Chats) {
        header(ui.selected == Network::MeshCore ? "MeshCore / rooms" : "Meshtastic / rooms");
        drawList();
        button(8, 199, 96, 37, "Advertise");
        button(108, 199, 104, 37, ui.selected == Network::MeshCore ? "Add channel" : "Add room");
        button(216, 199, 96, 37, "Settings");
    } else if (ui.page == Page::Room) drawRoom();
    else if (ui.page == Page::ChannelConfig) drawChannelConfig();
    else if (ui.page == Page::ChannelType) drawChannelType();
    else if (ui.page == Page::KeyShare) drawKeyShare();
    else if (ui.page == Page::ConfirmRemove) {
        header("Remove channel?");
        if (roomIndex < rooms[index(ui.selected)].count) {
            const char* room = rooms[index(ui.selected)].names[roomIndex];
            textAt(12, 52, room, Orange, textWidth(screen, room, 2) > 294 ? 1 : 2);
        }
        textAt(12, 91, "Remove channel and history?", Muted);
        if (saveError) textAt(12, 120, "Could not save change", Red);
        button(8, 199, 145, 37, "Cancel"); button(167, 199, 145, 37, "Remove");
    } else if (ui.page == Page::Settings || ui.page == Page::NetworkSettings || ui.page == Page::Advanced) drawMenu();
    else if (ui.page == Page::Contacts) {
        header("MeshCore / contacts"); drawList(); button(8,199,145,37,"Back");
    }
    else if (ui.page == Page::ContactDetail || ui.page == Page::ConfirmContact) {
        header(ui.page==Page::ContactDetail?"Contact":"Remove contact?");
        if (contactIndex<contacts.count) {
            const Contact& c=contacts.items[contactIndex]; char key[32];
            snprintf(key,sizeof key,"%02x%02x%02x%02x...%02x%02x",c.publicKey[0],c.publicKey[1],c.publicKey[2],c.publicKey[3],c.publicKey[30],c.publicKey[31]);
            textAt(12,52,c.name,Orange,0); textAt(12,88,key,White);
        }
        button(8,199,145,37,"Back"); button(167,199,145,37,ui.page==Page::ContactDetail?"Remove":"Confirm");
    }
    else if (ui.page == Page::Pairing) {
        header("Bluetooth pairing");
        char pin[24]; snprintf(pin,sizeof pin,"%06lu",(unsigned long)blePin());
        textAt(12,55,bleEnabled()?"Pairing PIN":"Enable Bluetooth first",Orange);
        if (bleEnabled()) textAt(12,92,pin,White,2);
        textAt(12,150,"Use the MeshCore app to connect.",Muted,0);
        button(8,199,145,37,"Back");
    }
    else if (ui.page == Page::ProfileEntry) {
        header(editing==Item::ShortName ? "Meshtastic / short name" : "Node name");
        box(8,50,304,50); textAt(14,64,entry,White);
        textAt(12,120,"Type with the T-Deck keyboard.",Muted);
        if (saveError) textAt(12,165,"Invalid name or save failed",Red,0);
        button(8,199,145,37,"Cancel"); button(167,199,145,37,"Save");
    }
    else if (ui.page == Page::ClockEntry) {
        header("Clock / UTC");
        time_t now = time(nullptr); char stamp[32] = "Clock not set";
        if (now >= 1700000000) { struct tm utc{}; gmtime_r(&now, &utc); strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", &utc); }
        textAt(12, 48, stamp, Orange);
        textAt(12, 82, "Enter UTC: YYYYMMDDHHMMSS", Muted);
        box(8, 112, 304, 38); textAt(16, 121, entry, White);
        textAt(12, 159, "Wi-Fi NTP and GPS can sync automatically", Muted, 0);
        button(8, 199, 145, 37, "Cancel"); button(167, 199, 145, 37, "Set clock");
        if (saveError) textAt(12, 180, "Invalid UTC date or time", Red, 0);
    }
    else if (ui.page == Page::Advertise) {
        header(ui.selected == Network::MeshCore ? "MeshCore / advertise" : "Meshtastic / node info");
        textAt(12, 50, ui.selected == Network::MeshCore ? "Broadcast your node identity" : "Broadcast node info on first channel", White, 0);
        textAt(12, 83, "Flood can be relayed by peers.", Muted);
        textAt(12, 108, "Zero hop reaches direct peers.", Muted);
        if (txNotice[0]) textAt(12, 162, txNotice, Yellow, 0);
        button(8, 199, 96, 37, "Back");
        button(108, 199, 96, 37, "Flood");
        button(208, 199, 104, 37, "Zero hop");
    }
    else if (ui.page == Page::Edit) drawEditor();
    else if (ui.page == Page::WifiSetup || ui.page == Page::RoomEntry || ui.page == Page::MessageEntry || ui.page == Page::KeyEntry) drawKeyboard();
    else if (ui.page == Page::Scan) {
        header("Radio scan status"); drawScanStatus(now);
        tripleFooter(device.scan ? "Pause" : "Resume", "Retry radio");
    } else if (ui.page == Page::WifiScan) {
        header("Wi-Fi discovery"); drawList(); tripleFooter("Retry", "Manual");
    } else if (ui.page == Page::WifiJoin) {
        header("Wi-Fi connection");
        textAt(12, 52, wifiSsid, Orange, 1);
        box(8, 80, 304, 91);
        textAt(18, 98, wifiJoinMessage(), White);
        if (wifiJoinState() == JoinState::Connected) {
            button(167, 199, 145, 37, "Done");
        } else if (wifiJoinState() != JoinState::Connecting) {
            button(8, 199, 96, 37, "Cancel");
            button(112, 199, 96, 37, "Edit");
            button(216, 199, 96, 37, "Retry");
        } else button(8, 199, 145, 37, "Cancel");
    }
    screen.endFrame();
}
bool startRx() {
    return radio.startReceive(RADIOLIB_SX126X_RX_TIMEOUT_INF,
        RADIOLIB_IRQ_RX_DEFAULT_FLAGS | (1UL << RADIOLIB_IRQ_PREAMBLE_DETECTED),
        RADIOLIB_IRQ_RX_DEFAULT_MASK) == RADIOLIB_ERR_NONE;
}
bool tune(Network n, uint32_t now) {
    const Modem m = modem(radios[index(n)]);
    receiving = false; scanHolding = false; ui.tunedTo(n, now);
    if (!radioReady) return false;
    int16_t result = radio.standby();
    if (!result) result = radio.setFrequency(m.mhz);
    if (!result) result = radio.setBandwidth(m.bandwidth);
    if (!result) result = radio.setSpreadingFactor(m.sf);
    if (!result) result = radio.setCodingRate(m.cr);
    if (!result) result = radio.setSyncWord(m.sync);
    unsigned idx = index(n);
    if (!result) result = radio.setOutputPower(device.txPower[idx]);
    if (!result) result = radio.setPreambleLength(device.preamble[idx]);
    if (!result) result = radio.setRxBoostedGainMode(device.rxBoost[idx], true);
    if (!result && !startRx()) result = -1;
    radioError = result;
    receiving = result == RADIOLIB_ERR_NONE;
    return receiving;
}
bool initRadio() {
    receiving = false; scanHolding = false;
    const Modem m = modem(radios[0]);
    radioError = radio.begin(m.mhz, m.bandwidth, m.sf, m.cr, m.sync, 10, 8, 1.8);
    radioReady = radioError == RADIOLIB_ERR_NONE;
    if (radioReady) {
        radioError = radio.setDio2AsRfSwitch(true);
        if (radioError) radioReady = false;
    }
    return radioReady && tune(ui.tuned, millis());
}
void rememberMessage(Network network, const char* room, const char* message) {
    RoomChat chat;
    loadChat(network, room, chat);
    if (!chat.append(message)) {
        snprintf(txNotice,sizeof txNotice,"Empty message / history skipped");
        Serial.println("Chat history: invalid or empty message"); return;
    }
    bool persisted=saveChat(network,room,chat);
    if (ui.selected==network && !strcmp(currentRoom(),room)) activeChat=chat;
    if (!persisted) {
        snprintf(txNotice,sizeof txNotice,"History in RAM / SD failed");
        Serial.println("Chat history: SD write failed; cached in RAM");
    }
}
CompanionFrame pendingFrames[16];
unsigned pendingHead=0, pendingCount=0;
void queueCompanion(const CompanionFrame& f) {
    if (!f.len) return;
    if (pendingCount==16) { pendingHead=(pendingHead+1)%16; --pendingCount; }
    pendingFrames[(pendingHead+pendingCount)%16]=f; ++pendingCount;
    if (bleConnected()) { CompanionFrame tick{}; tick.len=1; tick.bytes[0]=0x83; bleQueue(tick); }
}
void receiveChannel(const uint8_t* data, size_t len, uint32_t now) {
    static uint32_t seen[16]{};
    static unsigned next = 0;
    // Short-lived duplicate filter for repeated floods.
    uint32_t fingerprint = 2166136261u;
    for (size_t i = 0; i < len; ++i) fingerprint = (fingerprint ^ data[i]) * 16777619u;
    if (!fingerprint) fingerprint = 1;
    for (uint32_t old : seen) if (old == fingerprint) return;
    unsigned net = index(ui.tuned);
    for (unsigned i = 0; i < rooms[net].count; ++i) {
        if (!keyReady[net][i]) continue;
        WireText message;
        const char* room = rooms[net].names[i];
        bool ok = ui.tuned == Network::MeshCore ?
            decodeCoreText(channelKeys[net][i], data, len, message) :
            decodeTasticText(channelKeys[net][i], room, data, len, message);
        if (!ok) continue;
        if (ui.tuned==Network::MeshCore) {
            uint8_t path=(data[0]&3)==1 || (data[0]&3)==0 ? message.hops : 0xff;
            queueCompanion(companionChannelMessage(i,path,radio.getSNR(),message.timestamp,message.text));
        }
        char line[MessageSize];
        if (ui.tuned == Network::Meshtastic)
            snprintf(line, sizeof line, "%08lx: %.54s", (unsigned long)message.sender, message.text);
        else snprintf(line, sizeof line, "%.*s", int(sizeof line - 1), message.text);
        if (message.hopsKnown) {
            char body[MessageSize]; snprintf(body, sizeof body, "%s", line);
            snprintf(line, sizeof line, "[%u hops] %.66s", unsigned(message.hops), body);
        }
        char cleaned[MessageSize]; copyChatText(cleaned,sizeof cleaned,line);
        snprintf(line,sizeof line,"%s",cleaned);
        rememberMessage(ui.tuned, room, line);
        ui.record(ui.tuned, radio.getRSSI(), radio.getSNR(), now);
        cardDirty[net] = true;
        seen[next++ % 16] = fingerprint;
        if (ui.page == Page::Room && ui.selected == ui.tuned && !strcmp(currentRoom(), room))
            txNoticeDirty = true;
        return;
    }
}
void pollRadio(uint32_t now) {
    static uint32_t lastCheck = 0, lastChannel = 0;
    if (transmitting) {
        if ((radio.getIrqFlags() & RADIOLIB_SX126X_IRQ_TX_DONE) || uint32_t(now - txStarted) > txLimit) {
            bool done = (radio.getIrqFlags() & RADIOLIB_SX126X_IRQ_TX_DONE) != 0;
            radio.finishTransmit();
            transmitting = false;
            tune(txNetwork, now);
            if (!done) snprintf(txNotice, sizeof txNotice, "Transmit timed out");
            else if (txNetwork == Network::Meshtastic)
                snprintf(txNotice, sizeof txNotice, "Sent / limit %u hops", unsigned(device.mtHops));
            else snprintf(txNotice, sizeof txNotice, "Sent / hops unconfirmed");
            if (txIsAdvert) {
                snprintf(txNotice, sizeof txNotice, "%s", done ? "Advert sent / peers unconfirmed" : "Advert timed out");
                txIsAdvert = false;
            } else if (done) rememberMessage(txNetwork, txRoom, txText);
            txNoticeDirty = true;
        }
        return;
    }
    if (receiving && uint32_t(now - lastChannel) >= 500) {
        lastChannel = now;
        unsigned i = index(ui.tuned);
        float rssi = radio.getRSSI(false);
        if (rssi >= -150 && rssi <= -10) {
            if (!channelAt[i] || int(channelRssi[i]) != int(rssi)) cardDirty[i] = true;
            channelRssi[i] = rssi; channelAt[i] = now;
        }
    }
    if (receiving && uint32_t(now - lastCheck) >= 10) {
        lastCheck = now;
        uint32_t flags = radio.getIrqFlags();
        if (flags & RADIOLIB_SX126X_IRQ_RX_DONE) {
            uint8_t data[256];
            size_t length = radio.getPacketLength();
            int16_t result = length <= sizeof data ? radio.readData(data, length) : -1;
            if (result == RADIOLIB_ERR_NONE) {
                ++frames;
                if (ui.tuned==Network::MeshCore) {
                    bool added=false;
                    int idx=contacts.ingest(data,length,time(nullptr)>=1700000000?uint32_t(time(nullptr)):0,added);
                    if (idx>=0) {
                        saveContacts(contacts);
                        CompanionFrame f{};
                        if (added) f=companionContact(contacts.items[idx],0x8a);
                        else { f.len=33; f.bytes[0]=0x80; memcpy(f.bytes+1,contacts.items[idx].publicKey,32); }
                        bleQueue(f);
                    }
                }
                receiveChannel(data, length, now);
            }
            bool wasHolding = scanHolding;
            scanHolding = false;
            receiving = startRx();
            if (wasHolding) ui.dwellStart = now - 1000u;
        } else if (flags & RADIOLIB_SX126X_IRQ_PREAMBLE_DETECTED) {
            radio.clearIrq(1UL << RADIOLIB_IRQ_PREAMBLE_DETECTED);
            if (!scanHolding) { scanHolding = true; holdAt = now; }
        } else if (flags & (RADIOLIB_SX126X_IRQ_HEADER_ERR | RADIOLIB_SX126X_IRQ_CRC_ERR)) {
            radio.clearIrq(1UL << RADIOLIB_IRQ_HEADER_ERR | 1UL << RADIOLIB_IRQ_CRC_ERR);
            scanHolding = false;
        }
    }
    // Bound false-preamble holds. Long SF12 frames may need several seconds.
    if (scanHolding) {
        uint32_t limit = uint32_t(radio.getTimeOnAir(255) / 1000u) + 500u;
        if (limit < 1500u) limit = 1500u;
        if (limit > 15000u) limit = 15000u;
        if (uint32_t(now - holdAt) >= limit) {
            scanHolding = false;
            if (receiving) { radio.standby(); receiving = startRx(); }
        }
    }
    if (ui.shouldHop(now) && !bleConnected() && !scanHolding && radioReady) {
        if (tune(other(ui.tuned), now)) ++hops;
    }
}
void persist() { saveError = !saveSettings(device, radios); }
void leaveWifiScan() { endWifiScan(device.wifi); }
void goHome(uint32_t now) {
    if (ui.page == Page::WifiScan) leaveWifiScan();
    ui.home(); scrollY = 0; saveError = false;
    bleSetAvailable(true);
    if (bleConnected() && radioReady) tune(Network::MeshCore, now);
    else if (device.scan && radioReady) tune(other(ui.tuned), now);
    else if (!receiving && radioReady) tune(ui.tuned, now);
}
void openMenu(Page page) { ui.page = page; scrollY = 0; saveError = false; }
void beginEdit(Item item) {
    editBack = ui.page; editing = item; editValue = itemValue(item); stepIndex = 0; ui.page = Page::Edit;
}
void chooseItem(Item item, uint32_t now) {
    switch (item) {
    case Item::NodeName: case Item::ShortName:
        editing=item; entry[0]=0; snprintf(entry,sizeof entry,"%s", item==Item::NodeName ? profiles[index(ui.selected)].name : profiles[1].shortName);
        ui.page=Page::ProfileEntry; break;
    case Item::Pairing: ui.page=Page::Pairing; break;
    case Item::ContactList: openMenu(Page::Contacts); break;
    case Item::AutoAdd: {
        uint8_t old=contacts.autoAdd;
        contacts.autoAdd=(old&0x1e)?(old&1):((old&1)|0x1e);
        if (!saveContacts(contacts)) { contacts.autoAdd=old; saveError=true; }
        break;
    }
    case Item::TxEnabled: case Item::ShareLocation: {
        Profile old[2]={profiles[0],profiles[1]};
        if (item==Item::TxEnabled) profiles[index(ui.selected)].txEnabled=!profiles[index(ui.selected)].txEnabled;
        else profiles[0].shareLocation=!profiles[0].shareLocation;
        if (!saveProfiles(profiles)) { profiles[0]=old[0]; profiles[1]=old[1]; saveError=true; }
        break;
    }
    case Item::Clock:
        entry[0] = 0; ui.page = Page::ClockEntry; break;
    case Item::Advanced:
        openMenu(Page::Advanced); break;
    case Item::Boost: {
        unsigned i = index(ui.selected); bool old = device.rxBoost[i]; device.rxBoost[i] = !old;
        if (ui.tuned == ui.selected && !tune(ui.selected, now)) {
            device.rxBoost[i] = old; tune(ui.selected, millis()); saveError = true;
        } else persist();
        break;
    }
    case Item::RxReset: {
        if (!radioReady) { saveError = true; break; }
        Network active = ui.tuned;
        radio.standby(); receiving = false;
        int16_t result = radio.setRxBoostedGainMode(false, true);
        if (!result) result = radio.setRxBoostedGainMode(device.rxBoost[index(active)], true);
        bool restored = tune(active, millis()); saveError = result != 0 || !restored;
        break;
    }
    case Item::Sound:
        device.sound = !device.sound;
        if (device.sound) playTestTone(device.volume);
        persist(); break;
    case Item::Wifi:
        device.wifi = !device.wifi; setWifi(device.wifi); persist(); break;
    case Item::Bluetooth: {
        bool wanted = !bluetoothOn();
        if (setBluetooth(wanted)) {
            device.bluetooth=wanted; ui.scanning=device.scan && !bleConnected();
            if (wanted) bleSetAvailable(ui.page!=Page::Chats || ui.selected==Network::MeshCore);
            persist();
        } else saveError = true;
        break;
    }
    case Item::Scan:
        device.scan = !device.scan; ui.scanning = device.scan && !bleConnected(); persist(); break;
    case Item::WifiScan:
        startWifiScan(); openMenu(Page::WifiScan); lastWifiCount = -3; break;
    case Item::WifiSetup:
        roomEntry = false;
        keyboardPassword = keyboardUpper = keyboardSymbols = false;
        entry[0] = wifiSsid[0] = 0; ui.page = Page::WifiSetup; break;
    default: beginEdit(item); break;
    }
    (void)now;
}
int32_t limited(int32_t v) {
    int32_t lo = 0, hi = 0;
    switch (editing) {
    case Item::Brightness: lo = 10; hi = 100; break;
    case Item::Volume: hi = 100; break;
    case Item::Timeout: hi = 300; break;
    case Item::Preset: hi = mtPresetCount(); break;
    case Item::Frequency: lo = 150000; hi = 960000; break;
    case Item::Bandwidth: hi = sizeof bandwidths / sizeof *bandwidths - 1; break;
    case Item::Sf: lo = 5; hi = 12; break;
    case Item::Cr: lo = 5; hi = 8; break;
    case Item::Sync: hi = 255; break;
    case Item::Power: lo = -9; hi = 22; break;
    case Item::Preamble: lo = 8; hi = 64; break;
    case Item::HopLimit: hi = 7; break;
    case Item::ContactHops: hi=64; break;
    default: break;
    }
    return v < lo ? lo : v > hi ? hi : v;
}
void commitEdit(uint32_t now) {
    auto& r = radios[index(ui.selected)];
    RadioSettings previous = r; DeviceSettings previousDevice = device;
    switch (editing) {
    case Item::Brightness: device.brightness = editValue; setBrightness(device.brightness); break;
    case Item::Timeout: device.timeout = editValue; break;
    case Item::Volume: device.volume = editValue; break;
    case Item::Preset: applyMtPreset(r, editValue); break;
    case Item::Frequency: r.khz = editValue; break;
    case Item::Bandwidth: r.bwIndex = editValue; break;
    case Item::Sf: r.sf = editValue; break;
    case Item::Cr: r.cr = editValue; break;
    case Item::Sync: r.sync = editValue; break;
    case Item::Power: device.txPower[index(ui.selected)] = editValue; break;
    case Item::Preamble: device.preamble[index(ui.selected)] = editValue; break;
    case Item::HopLimit: device.mtHops = editValue; break;
    case Item::ContactHops: {
        uint8_t old=contacts.maxHops; contacts.maxHops=editValue;
        if (!saveContacts(contacts)) { contacts.maxHops=old; saveError=true; }
        ui.page=editBack; return;
    }
    default: break;
    }
    if (editBack == Page::NetworkSettings || editBack == Page::Advanced) {
        ui.samples[index(ui.selected)].valid = false;
        cardDirty[index(ui.selected)] = true;
        if (ui.tuned == ui.selected && !tune(ui.selected, now)) {
            r = previous; device = previousDevice;
            tune(ui.selected, millis());
            saveError = true;
            ui.page = editBack;
            return;
        }
    }
    persist(); ui.page = editBack;
}
bool createChannel(const char* name, const ChannelKey& key) {
    unsigned n = index(ui.selected);
    RoomList& list = rooms[n];
    RoomList previous = list;
    if (!list.add(name)) return false;
    const char* storedName = list.names[list.count - 1];
    if (!saveKey(ui.selected, storedName, key)) { list = previous; return false; }
    if (!saveRooms(rooms)) {
        removeKey(ui.selected, storedName); list = previous; return false;
    }
    unsigned i = list.count - 1;
    channelKeys[n][i] = key; keyReady[n][i] = true;
    memset(entry, 0, sizeof entry); memset(pendingName, 0, sizeof pendingName);
    roomEntry = false; channelFlow = ChannelFlow::Room;
    ui.page = Page::Chats; scrollY = maxScroll(list.count); saveError = false;
    return true;
}
void finishRoom() {
    if (channelFlow == ChannelFlow::JoinTag) {
        char normalized[RoomNameSize]; ChannelKey key;
        if (!normalizeHashtag(entry, normalized) || !hashtagKey(normalized, key) ||
            !createChannel(normalized, key)) saveError = true;
        return;
    }
    if (channelFlow == ChannelFlow::CreatePrivate || channelFlow == ChannelFlow::JoinPrivate) {
        const char* name = entry;
        while (*name == ' ') ++name;
        size_t len = strlen(name);
        while (len && name[len - 1] == ' ') --len;
        if (!len || len >= RoomNameSize || *name == '#') { saveError = true; return; }
        memcpy(pendingName, name, len); pendingName[len] = 0;
        if (channelFlow == ChannelFlow::JoinPrivate) {
            memset(entry, 0, sizeof entry); roomEntry = false;
            keyboardUpper = keyboardSymbols = false; ui.page = Page::KeyEntry; saveError = false;
            return;
        }
        ChannelKey key{}; key.len = 16; esp_fill_random(key.bytes, key.len);
        if (!createChannel(pendingName, key)) saveError = true;
        return;
    }
    RoomList& list = rooms[index(ui.selected)];
    RoomList previous = list;
    if (!list.add(entry)) { saveError = true; return; }
    if (!saveRooms(rooms)) { list = previous; saveError = true; return; }
    unsigned n = index(ui.selected);
    keyReady[n][list.count - 1] = loadKey(ui.selected, list.names[list.count - 1], channelKeys[n][list.count - 1]);
    memset(entry, 0, sizeof entry); roomEntry = false;
    ui.page = Page::Chats; scrollY = maxScroll(list.count); saveError = false;
}
void finishMessage() {
    if (roomIndex >= rooms[index(ui.selected)].count) return;
    unsigned net = index(ui.selected);
    const char* room = currentRoom();
    ui.page = Page::Room;
    if (!profiles[net].txEnabled) { snprintf(txNotice,sizeof txNotice,"Transmit disabled"); return; }
    if (!keyReady[net][roomIndex]) { snprintf(txNotice, sizeof txNotice, "Configure channel key first"); return; }
    if (!entry[0]) { snprintf(txNotice, sizeof txNotice, "Empty message"); return; }
    if (!radioReady || !receiving || ui.tuned != ui.selected) {
        snprintf(txNotice, sizeof txNotice, "Radio unavailable"); return;
    }
    uint8_t packet[256]; size_t len = 0;
    bool ok = false;
    if (ui.selected == Network::MeshCore) {
        time_t now = time(nullptr);
        if (now < 1700000000) {
            snprintf(txNotice, sizeof txNotice, "Clock required / GPS or Wi-Fi"); return;
        }
        ok = encodeCoreText(channelKeys[net][roomIndex], profiles[0].name, entry, uint32_t(now), packet, sizeof packet, len);
    } else {
        uint32_t node = uint32_t(ESP.getEfuseMac() >> 16);
        uint32_t id = esp_random(); if (!id) id = 1;
        ok = encodeTasticText(channelKeys[net][roomIndex], room, node, id, entry, packet, sizeof packet, len, device.mtHops);
    }
    if (!ok) { snprintf(txNotice, sizeof txNotice, "Cannot encode message"); return; }
    snprintf(txRoom, sizeof txRoom, "%s", room); snprintf(txText, sizeof txText, "%s", entry);
    txNetwork = ui.selected;
    radio.standby(); receiving = false; scanHolding = false;
    int16_t result = radio.startTransmit(packet, len);
    if (result != RADIOLIB_ERR_NONE) {
        tune(txNetwork, millis()); snprintf(txNotice, sizeof txNotice, "Radio transmit failed"); return;
    }
    txIsAdvert = false; transmitting = true; txStarted = millis();
    txLimit = uint32_t(radio.getTimeOnAir(len) / 1000u) + 3000u;
    snprintf(txNotice, sizeof txNotice, "Transmitting...");
    memset(entry, 0, sizeof entry); saveError = false;
}
void applyKey(const ChannelKey& key) {
    const char* room = currentRoom();
    if (!*room || !saveKey(ui.selected, room, key)) { saveError = true; return; }
    unsigned net = index(ui.selected);
    channelKeys[net][roomIndex] = key; keyReady[net][roomIndex] = true;
    memset(entry, 0, sizeof entry); saveError = false; ui.page = Page::ChannelConfig;
}
size_t entryLimit() {
    return ui.page == Page::KeyEntry ? 64 : ui.page == Page::MessageEntry ? MessageSize - 1 :
           roomEntry ? RoomNameSize - 1 : keyboardPassword ? 64 : 32;
}
void keyboardTap(int x, int y) {
    if (y >= 68 && y < 164) {
        int row = (y - 68) / 24, col = (x - 2) / 31;
        const char* keys = keyboardRow(row);
        if (x >= 2 && col >= 0 && unsigned(col) < strlen(keys)) {
            size_t n = strlen(entry), limit = entryLimit();
            if (n < limit) { entry[n] = keys[col]; entry[n + 1] = 0; }
        }
    } else if (y >= 165 && y < 195) {
        if (x < 65) keyboardUpper = !keyboardUpper;
        else if (x < 129) keyboardSymbols = !keyboardSymbols;
        else if (x < 193) {
            size_t n = strlen(entry), limit = entryLimit();
            if (n < limit) { entry[n] = ' '; entry[n + 1] = 0; }
        } else if (x < 257) {
            size_t n = strlen(entry); if (n) entry[n - 1] = 0;
        } else if (ui.page == Page::KeyEntry) {
            ChannelKey key;
            if (!parseChannelKey(entry, key)) saveError = true;
            else if (channelFlow == ChannelFlow::JoinPrivate) {
                if (!createChannel(pendingName, key)) saveError = true;
            } else applyKey(key);
        } else if (ui.page == Page::MessageEntry) finishMessage();
        else if (roomEntry) finishRoom();
        else if (!keyboardPassword && entry[0]) {
            snprintf(wifiSsid, sizeof wifiSsid, "%s", entry); entry[0] = 0;
            keyboardPassword = true; keyboardUpper = keyboardSymbols = false;
        } else if (keyboardPassword) {
            if (connectWifi(wifiSsid, entry)) {
                ui.page = Page::WifiJoin; lastJoinState = JoinState::Idle;
            } else { saveError = true; }
        }
    } else if (y >= 199 && x < 108) {
        memset(entry, 0, sizeof entry); memset(wifiSsid, 0, sizeof wifiSsid);
        if (ui.page == Page::KeyEntry && channelFlow == ChannelFlow::JoinPrivate) {
            memset(pendingName, 0, sizeof pendingName);
            channelFlow = ChannelFlow::Room; saveError = false; ui.page = Page::ChannelType;
        }
        else if (ui.page == Page::KeyEntry) { saveError = false; ui.page = Page::ChannelConfig; }
        else if (ui.page == Page::MessageEntry) { saveError = false; ui.page = Page::Room; }
        else if (roomEntry) {
            roomEntry = false; saveError = false;
            ui.page = channelFlow == ChannelFlow::Room ? Page::Chats : Page::ChannelType;
            channelFlow = ChannelFlow::Room;
        }
        else openMenu(Page::Settings);
    }
}
bool textPage() {
    return ui.page == Page::WifiSetup || ui.page == Page::RoomEntry ||
           ui.page == Page::MessageEntry || ui.page == Page::KeyEntry;
}
time_t utcEpoch(int year, int month, int day, int hour, int minute, int second);
void setClockEntry() {
    if (strlen(entry) != 14) { saveError = true; return; }
    for (const char* p = entry; *p; ++p) if (*p < '0' || *p > '9') { saveError = true; return; }
    int y, mo, d, h, mi, sec;
    if (sscanf(entry, "%4d%2d%2d%2d%2d%2d", &y, &mo, &d, &h, &mi, &sec) != 6) { saveError = true; return; }
    time_t epoch = utcEpoch(y, mo, d, h, mi, sec);
    if (!epoch) { saveError = true; return; }
    timeval tv{epoch, 0};
    if (settimeofday(&tv, nullptr) != 0) { saveError = true; return; }
    entry[0] = 0; openMenu(Page::Settings);
}
void sendAdvert(bool flood) {
    if (transmitting) return;
    if (!profiles[index(ui.selected)].txEnabled) { snprintf(txNotice,sizeof txNotice,"Transmit disabled"); return; }
    if (!radioReady || !receiving || ui.tuned != ui.selected) {
        snprintf(txNotice, sizeof txNotice, "Radio unavailable"); return;
    }
    uint8_t packet[256]; size_t len = 0; bool ok = false;
    if (ui.selected == Network::MeshCore) {
        time_t now = time(nullptr);
        if (now < 1700000000) { snprintf(txNotice, sizeof txNotice, "Set clock in device settings"); return; }
        uint8_t pub[32], priv[64];
        if (loadIdentity(pub, priv)) ok = coreAdvert(pub, priv, profiles[0].name, uint32_t(now), flood, packet, sizeof packet, len,
            profiles[0].shareLocation && ui.gps.valid && uint32_t(millis()-ui.gps.at)<15000 ? &ui.gps : nullptr);
        memset(priv, 0, sizeof priv);
    } else {
        unsigned n = index(ui.selected);
        if (!rooms[n].count || !keyReady[n][0]) {
            snprintf(txNotice, sizeof txNotice, "Configure first channel"); return;
        }
        uint32_t node = uint32_t(ESP.getEfuseMac() >> 16);
        uint32_t id = esp_random(); if (!id) id = 1;
        ok = tasticAdvert(channelKeys[n][0], rooms[n].names[0], node, id,
                          flood ? device.mtHops : 0, packet, sizeof packet, len, profiles[1].name, profiles[1].shortName);
    }
    if (!ok) { snprintf(txNotice, sizeof txNotice, "Could not encode advert"); return; }
    radio.standby(); receiving = false; scanHolding = false;
    if (radio.startTransmit(packet, len) != RADIOLIB_ERR_NONE) {
        tune(ui.selected, millis()); snprintf(txNotice, sizeof txNotice, "Radio transmit failed"); return;
    }
    txNetwork = ui.selected; txIsAdvert = true; transmitting = true; txStarted = millis();
    txLimit = uint32_t(radio.getTimeOnAir(len) / 1000u) + 3000u;
    snprintf(txNotice, sizeof txNotice, "Advertising...");
}
void backPage(uint32_t now) {
    switch (ui.page) {
    case Page::ClockEntry: entry[0] = 0; openMenu(Page::Settings); break;
    case Page::Pairing: openMenu(Page::Settings); break;
    case Page::GpsStatus: goHome(now); break;
    case Page::Contacts: openMenu(Page::NetworkSettings); break;
    case Page::ContactDetail: ui.page=Page::Contacts; break;
    case Page::ConfirmContact: ui.page=Page::ContactDetail; break;
    case Page::ProfileEntry: entry[0]=0; openMenu(Page::NetworkSettings); break;
    case Page::Advanced: openMenu(Page::NetworkSettings); break;
    case Page::Edit: ui.page = editBack; break;
    case Page::Advertise: case Page::Room: case Page::ChannelType:
        entry[0]=0; ui.page = Page::Chats; scrollY = 0; saveError = false; txNotice[0] = 0; break;
    case Page::ChannelConfig: case Page::ConfirmRemove: ui.page = Page::Room; break;
    case Page::KeyShare: ui.page = Page::ChannelConfig; break;
    case Page::WifiScan: leaveWifiScan(); openMenu(Page::Settings); break;
    case Page::WifiJoin: cancelWifiJoin(device.wifi); openMenu(Page::Settings); break;
    case Page::Chats: case Page::Settings: case Page::NetworkSettings: case Page::Scan: goHome(now); break;
    default: return;
    }
}
void saveProfileEntry() {
    unsigned i=index(ui.selected); bool shortName=editing==Item::ShortName;
    if (!validProfileName(entry,shortName?4:(i==0?31:24),i==0)) { saveError=true; return; }
    Profile old=profiles[i];
    snprintf(shortName?profiles[i].shortName:profiles[i].name,shortName?5:32,"%s",entry);
    if (!saveProfiles(profiles)) { profiles[i]=old; saveError=true; return; }
    entry[0]=0; openMenu(Page::NetworkSettings);
}
void physicalKey(int key) {
    if (transmitting) return;
    if (ui.page==Page::Room) {
        if (key=='\r' || key=='\n') finishMessage();
        else if (key==27) { entry[0]=0; backPage(millis()); }
        else if (key=='\b' || key==127) { size_t n=strlen(entry); if (n) entry[n-1]=0; }
        else if (key>=32 && key<=126) {
            size_t n=strlen(entry); if (n<MessageSize-1) { entry[n]=char(key); entry[n+1]=0; }
        }
        if (key=='\r' || key=='\n' || key==27) draw(millis());
        else redrawEntry();
        return;
    }
    if (ui.page==Page::ProfileEntry) {
        if (key==27) backPage(millis());
        else if (key=='\r' || key=='\n') saveProfileEntry();
        else if (key=='\b' || key==127) { size_t n=strlen(entry); if (n) entry[n-1]=0; }
        else if (key>=32 && key<=126 && strlen(entry)<31) { size_t n=strlen(entry); entry[n]=char(key); entry[n+1]=0; }
        if (key=='\r' || key=='\n' || key==27) draw(millis());
        else redrawEntry();
        return;
    }
    if (ui.page == Page::ClockEntry) {
        if (key == 27) backPage(millis());
        else if (key == '\r' || key == '\n') setClockEntry();
        else if (key == '\b' || key == 127) { size_t n = strlen(entry); if (n) entry[n-1] = 0; }
        else if (key >= '0' && key <= '9' && strlen(entry) < 14) { size_t n = strlen(entry); entry[n] = char(key); entry[n+1] = 0; }
        if (key=='\r' || key=='\n' || key==27) draw(millis());
        else redrawEntry();
        return;
    }
    if (!textPage()) {
        if (key == 27 || key == '\b' || key == 127) { backPage(millis()); draw(millis()); }
        return;
    }
    Page before=ui.page;
    if (key == '\r' || key == '\n') keyboardTap(280, 180);
    else if (key == 27) keyboardTap(50, 210);
    else if (key == '\b' || key == 127) {
        size_t n = strlen(entry); if (n) entry[n - 1] = 0;
    } else if (key >= 32 && key <= 126) {
        size_t n = strlen(entry);
        if (n < entryLimit()) { entry[n] = char(key); entry[n + 1] = 0; }
    } else return;
    if (ui.page!=before || key=='\r' || key=='\n' || key==27) draw(millis());
    else redrawEntry();
}
void listTap(int x, int y, uint32_t now) {
    if (x < 8 || x >= 312) return;
    int row = listRowAt(y, scrollY, listCount());
    if (row < 0) return;
    unsigned k = unsigned(row);
    if (ui.page==Page::Contacts) { contactIndex=k; ui.page=Page::ContactDetail; }
    else if (ui.page == Page::Chats) {
        roomIndex = k; loadChat(ui.selected, rooms[index(ui.selected)].names[k], activeChat);
        entry[0]=0; txNotice[0] = 0;
        ui.page = Page::Room;
    }
    else if (ui.page == Page::WifiScan) {
        if (!wifiScanSsid(k, wifiSsid)) return;
        leaveWifiScan();
        roomEntry = false; keyboardPassword = true; keyboardUpper = keyboardSymbols = false;
        entry[0] = 0; ui.page = Page::WifiSetup;
    } else {
        unsigned count; const Item* items = menuItems(count);
        if (k < count) chooseItem(items[k], now);
    }
}
bool companionRemoveContact(const uint8_t key[32]);
void restartGps(unsigned mode);
void tap(int x, int y, uint32_t now) {
    if (hasList() && y >= ListTop && y < ListBottom) {
        listTap(x, y, now); draw(now); return;
    }
    if (ui.page == Page::Dashboard) {
        switch (hit(ui.page, x, y)) {
        case Action::Core: case Action::Tastic: {
            Network n = hit(ui.page, x, y) == Action::Core ? Network::MeshCore : Network::Meshtastic;
            if (bleConnected() && n != Network::MeshCore) {
                snprintf(txNotice,sizeof txNotice,"Turn Bluetooth off to use Meshtastic"); break;
            }
            bleSetAvailable(n==Network::MeshCore);
            ui.select(n); tune(n, now); scrollY = 0; break;
        }
        case Action::Gps: ui.page=Page::GpsStatus; break;
        case Action::Settings: openMenu(Page::Settings); break;
        case Action::Scan: openMenu(Page::Scan); break;
        default: return;
        }
    } else if (ui.page==Page::GpsStatus) {
        if (y>=199 && x<155) goHome(now);
        else if (y>=199 && x>=167) restartGps(gpsMode);
        else if (y>=164 && y<194) {
            unsigned mode=x<108?0:x<212?1:2;
            restartGps(mode);
            Preferences p; if (p.begin("forge-gps",false)) { p.putUChar("mode",mode); p.end(); }
        }
    } else if (ui.page==Page::Contacts && y>=199 && x<155) backPage(now);
    else if (ui.page==Page::ContactDetail && y>=199) {
        if (x<153) backPage(now); else if (x>=167) ui.page=Page::ConfirmContact;
    } else if (ui.page==Page::ConfirmContact && y>=199) {
        if (x<153) backPage(now);
        else if (x>=167 && contactIndex<contacts.count) {
            Contact c=contacts.items[contactIndex];
            if (companionRemoveContact(c.publicKey)) { ui.page=Page::Contacts; scrollY=0; }
        }
    } else if (ui.page == Page::ProfileEntry && y>=199) {
        if (x<153) backPage(now); else if (x>=167) saveProfileEntry();
    } else if (ui.page == Page::Pairing && y>=199 && x<155) backPage(now);
    else if (ui.page == Page::ClockEntry && y >= 199) {
        if (x < 153) backPage(now);
        else if (x >= 167) setClockEntry();
    } else if (ui.page == Page::Advertise && y >= 199) {
        if (x < 104) backPage(now);
        else if (x >= 108 && x < 204) sendAdvert(true);
        else if (x >= 208) sendAdvert(false);
    } else if (ui.page == Page::Chats && y >= 199) {
        if (x >= 8 && x < 104) { txNotice[0] = 0; ui.page = Page::Advertise; }
        else if (x >= 108 && x < 212) {
            if (rooms[index(ui.selected)].count >= MaxRooms) {
                textAt(8, 180, "Room limit reached", Red, 0); return;
            }
            keyboardPassword = keyboardUpper = keyboardSymbols = false;
            entry[0] = 0; saveError = false; channelFlow = ChannelFlow::Room;
            if (ui.selected == Network::MeshCore) { roomEntry = false; ui.page = Page::ChannelType; }
            else { roomEntry = true; ui.page = Page::RoomEntry; }
        } else if (x >= 216 && x < 312) openMenu(Page::NetworkSettings);
        else return;
    } else if (ui.page == Page::Settings || ui.page == Page::NetworkSettings || ui.page == Page::Advanced) {
        if (y >= 199 && x < 155) {
            if (ui.page == Page::Advanced) openMenu(Page::NetworkSettings); else goHome(now);
        } else return;
    } else if (ui.page == Page::Scan && y >= 199) {
        if (x < 108) goHome(now);
        else if (x >= 112 && x < 208) {
            device.scan = !device.scan; ui.scanning = device.scan && !bleConnected(); ui.locked = false;
            scanHolding = false; ui.dwellStart = now; persist();
        } else if (x >= 216) { scanHolding = false; initRadio(); }
        else return;
    } else if (ui.page == Page::WifiScan && y >= 199) {
        if (x < 108) { leaveWifiScan(); openMenu(Page::Settings); }
        else if (x < 208) { startWifiScan(); scrollY = 0; lastWifiCount = -3; }
        else {
            leaveWifiScan(); roomEntry = keyboardPassword = keyboardUpper = keyboardSymbols = false;
            entry[0] = wifiSsid[0] = 0; ui.page = Page::WifiSetup;
        }
    } else if (ui.page == Page::WifiJoin && y >= 199) {
        JoinState state = wifiJoinState();
        if (state == JoinState::Connected && x >= 167) {
            if (!device.wifi) { device.wifi = true; persist(); }
            memset(entry, 0, sizeof entry); memset(wifiSsid, 0, sizeof wifiSsid);
            openMenu(Page::Settings);
        } else if (state != JoinState::Connected && x < 108) {
            cancelWifiJoin(device.wifi);
            memset(entry, 0, sizeof entry); memset(wifiSsid, 0, sizeof wifiSsid);
            openMenu(Page::Settings);
        } else if (state != JoinState::Connecting && state != JoinState::Connected && x >= 112 && x < 208) {
            cancelWifiJoin(device.wifi);
            keyboardPassword = true; roomEntry = false; ui.page = Page::WifiSetup;
        } else if (state != JoinState::Connecting && state != JoinState::Connected && x >= 216) {
            connectWifi(wifiSsid, entry); lastJoinState = JoinState::Idle;
        } else return;
    } else if (ui.page == Page::Room && y >= 199) {
        if (x<104) { entry[0]=0; ui.page=Page::Chats; saveError=false; txNotice[0]=0; }
        else if (x>=112 && x<208) finishMessage();
        else if (x>=216) { saveError=false; ui.page=Page::ChannelConfig; }
        else return;
    } else if (ui.page == Page::ChannelType) {
        saveError = false;
        if (y >= 199 && x < 108) { channelFlow = ChannelFlow::Room; ui.page = Page::Chats; }
        else if (y >= 48 && y < 103 && (x < 153 || x >= 167)) {
            channelFlow = x < 153 ? ChannelFlow::CreatePrivate : ChannelFlow::JoinPrivate;
            roomEntry = true; entry[0] = 0; ui.page = Page::RoomEntry;
        } else if (y >= 115 && y < 170 && x < 153) {
            channelFlow = ChannelFlow::JoinTag; roomEntry = true;
            snprintf(entry, sizeof entry, "#"); ui.page = Page::RoomEntry;
        } else if (y >= 115 && y < 170 && x >= 167) {
            ChannelKey key;
            if (!corePublicKey(key) || !createChannel("Public", key)) saveError = true;
        } else return;
    } else if (ui.page == Page::KeyShare && y >= 199 && x < 108) {
        ui.page = Page::ChannelConfig;
    } else if (ui.page == Page::ChannelConfig) {
        if (y >= 199 && x < 108) ui.page = Page::Room;
        else if (y >= 199 && x >= 216) ui.page = Page::ConfirmRemove;
        else if (ui.selected == Network::MeshCore && currentRoom()[0] == '#' &&
                 y >= 170 && y < 195 && x >= 112) {
            ChannelKey key;
            if (hashtagKey(currentRoom(), key)) applyKey(key); else saveError = true;
        }
        else if (y >= 130 && y < 167 && x < 153) {
            memset(entry, 0, sizeof entry); keyboardUpper = keyboardSymbols = false;
            saveError = false; ui.page = Page::KeyEntry;
        } else if (y >= 130 && y < 167 && x >= 167) {
            ChannelKey key;
            if (ui.selected == Network::MeshCore) {
                if (!keyReady[index(ui.selected)][roomIndex]) { saveError = true; draw(now); return; }
                ui.page = Page::KeyShare;
            } else defaultChannelKey(key);
            if (ui.selected != Network::MeshCore) applyKey(key);
        } else return;
    } else if (ui.page == Page::ConfirmRemove && y >= 199) {
        if (x < 153) ui.page = Page::Room;
        else if (x >= 167) {
            RoomList previous = rooms[index(ui.selected)];
            char removed[RoomNameSize]{};
            if (roomIndex < previous.count) snprintf(removed, sizeof removed, "%s", previous.names[roomIndex]);
            if (rooms[index(ui.selected)].remove(roomIndex) && saveRooms(rooms)) {
                removeChat(ui.selected, removed);
                removeKey(ui.selected, removed);
                unsigned net = index(ui.selected);
                for (unsigned i = 0; i < MaxRooms; ++i) {
                    keyReady[net][i] = i < rooms[net].count && loadKey(ui.selected, rooms[net].names[i], channelKeys[net][i]);
                }
                ui.page = Page::Chats; scrollY = 0;
            } else { rooms[index(ui.selected)] = previous; saveError = true; }
        } else return;
    } else if (ui.page == Page::Edit) {
        if (y >= 199) {
            if (x < 153) ui.page = editBack;
            else if (x >= 167) commitEdit(now);
            else return;
        } else if (y >= 101 && y < 148) {
            if (x >= 12 && x < 96) editValue = limited(editValue - step());
            else if (x >= 112 && x < 208) editValue = limited(editValue + step());
            else if (x >= 224 && x < 308) ++stepIndex;
            else return;
        } else if (editing == Item::Volume && y >= 155 && y < 187 && x >= 112)
            playTestTone(editValue);
        else return;
    } else if (textPage()) {
        #if FORGE_TOUCH_KEYBOARD
        keyboardTap(x, y);
        #else
        if (y >= 199 && x < 108) keyboardTap(50, 210);
        else if (y >= 199 && x >= 167) keyboardTap(280, 180);
        else return;
        #endif
    }
    else return;
    draw(now);
}
time_t utcEpoch(int year, int month, int day, int hour, int minute, int second) {
    auto leap = [](int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); };
    if (year < 2023 || year > 2099 || month < 1 || month > 12 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return 0;
    int months[] = {31,28 + int(leap(year)),31,30,31,30,31,31,30,31,30,31};
    if (day < 1 || day > months[month - 1]) return 0;
    int64_t days = 0;
    for (int y = 1970; y < year; ++y) days += 365 + int(leap(y));
    for (int m = 1; m < month; ++m) days += months[m - 1];
    return time_t((days + day - 1) * 86400 + hour * 3600 + minute * 60 + second);
}
void restartGps(unsigned mode) {
    gpsMode=mode<=2?mode:0;
    gpsRateIndex=gpsMode==1?1:0;
    Serial1.end(); Serial1.setRxBufferSize(1024);
    Serial1.begin(gpsRates[gpsRateIndex],SERIAL_8N1,GpsRx,GpsTx);
    gpsRateStart=millis(); gnss.reset(); ui.gps.valid=false; gpsDirty=true;
}
void pollGps(uint32_t now) {
    while (Serial1.available()) {
        char c=char(Serial1.read()); Position old=ui.gps;
        if (!gnss.status.bytes) gpsDirty=true;
        bool first=!gnss.status.hasSentence;
        if (!gnss.feed(c,now,ui.gps)) continue;
        if (first) gpsDirty=true;
        if (old.valid!=ui.gps.valid || old.lat!=ui.gps.lat || old.lon!=ui.gps.lon) gpsDirty=true;
        if (!strncmp(gnss.sentence()+3,"RMC",3)) {
                if (ui.gps.valid && time(nullptr) < 1700000000) {
                    const char* field = gnss.sentence();
                    const char* timeField = nullptr;
                    for (unsigned i = 0; i < 9 && field; ++i) {
                        field = strchr(field, ',');
                        if (field) { ++field; if (i == 0) timeField = field; }
                    }
                    if (field && timeField && strlen(field) >= 6 && strlen(timeField) >= 6) {
                        int hh, mm, ss, dd, mo, yy;
                        if (sscanf(timeField, "%2d%2d%2d", &hh, &mm, &ss) == 3 &&
                            sscanf(field, "%2d%2d%2d", &dd, &mo, &yy) == 3 &&
                            hh < 24 && mm < 60 && ss < 60 && dd >= 1 && dd <= 31 && mo >= 1 && mo <= 12) {
                            time_t epoch = utcEpoch(2000 + yy, mo, dd, hh, mm, ss);
                            if (epoch >= 1700000000) { timeval tv{epoch, 0}; settimeofday(&tv, nullptr); }
                        }
                    }
                }
        }
    }
    if (!gpsMode) {
        bool stale=gnss.status.hasSentence && uint32_t(now-gnss.status.lastSentence)>20000u;
        bool searching=!gnss.status.hasSentence && uint32_t(now-gpsRateStart)>8000u;
        if (stale || searching) {
            gpsRateIndex^=1;
            Serial1.end(); Serial1.setRxBufferSize(1024);
            Serial1.begin(gpsRates[gpsRateIndex],SERIAL_8N1,GpsRx,GpsTx);
            gpsRateStart=now; gnss.reset(); ui.gps.valid=false; gpsDirty=true;
        }
    }
}
bool companionRemoveContact(const uint8_t key[32]) {
    int i=contacts.find(key); if (i<0) return false;
    ContactBook old=contacts;
    if (!contacts.remove(key) || !saveContacts(contacts)) { contacts=old; return false; }
    return true;
}
class CoreCompanion final : public CompanionHost {
public:
    bool info(CoreInfo& out) override {
        uint8_t priv[64];
        if (!loadIdentity(out.publicKey,priv)) return false;
        memset(priv,0,sizeof priv);
        snprintf(out.name,sizeof out.name,"%s",profiles[0].name);
        out.frequencyKhz=radios[0].khz;
        out.bandwidthHz=uint32_t(bandwidths[radios[0].bwIndex]*1000+0.5f);
        out.sf=radios[0].sf; out.cr=radios[0].cr; out.power=device.txPower[0]; out.maxPower=22;
        out.locationPolicy=profiles[0].shareLocation?1:0;
        out.manualContacts=(contacts.autoAdd & 0x1e)?0:1;
        if (profiles[0].shareLocation && ui.gps.valid && uint32_t(millis()-ui.gps.at)<15000) {
            out.latitude=int32_t(ui.gps.lat*1000000); out.longitude=int32_t(ui.gps.lon*1000000);
        }
        return true;
    }
    bool setName(const char* name) override {
        if (!validProfileName(name,31,true)) return false;
        Profile old=profiles[0]; snprintf(profiles[0].name,sizeof profiles[0].name,"%s",name);
        if (!saveProfiles(profiles)) { profiles[0]=old; return false; }
        return true;
    }
    bool setRadio(uint32_t khz,uint32_t hz,uint8_t sf,uint8_t cr) override {
        if (transmitting) return false;
        int best=-1;
        for (unsigned i=0;i<sizeof bandwidths/sizeof *bandwidths;++i)
            if (fabsf(bandwidths[i]*1000-float(hz))<=20) { best=int(i); break; }
        if (best<0) return false;
        RadioSettings old=radios[0], next={khz,uint8_t(best),sf,cr,old.sync};
        if (!validRadio(next)) return false;
        radios[0]=next;
        if (ui.tuned==Network::MeshCore && !tune(Network::MeshCore,millis())) {
            radios[0]=old; tune(Network::MeshCore,millis()); return false;
        }
        if (!saveSettings(device,radios)) {
            radios[0]=old; if (ui.tuned==Network::MeshCore) tune(Network::MeshCore,millis()); return false;
        }
        return true;
    }
    bool setPower(int8_t power) override {
        if (transmitting || power < -9 || power > 22) return false;
        int8_t old=device.txPower[0]; device.txPower[0]=power;
        if (ui.tuned==Network::MeshCore && !tune(Network::MeshCore,millis())) {
            device.txPower[0]=old; tune(Network::MeshCore,millis()); return false;
        }
        if (!saveSettings(device,radios)) { device.txPower[0]=old; if (ui.tuned==Network::MeshCore) tune(Network::MeshCore,millis()); return false; }
        return true;
    }
    unsigned contactCount() override { return contacts.count; }
    bool contactAt(unsigned i,Contact& c) override { if (i>=contacts.count) return false; c=contacts.items[i]; return true; }
    bool removeContact(const uint8_t key[32]) override { return companionRemoveContact(key); }
    uint8_t autoAdd() override { return contacts.autoAdd; }
    uint8_t contactHops() override { return contacts.maxHops; }
    bool setOther(bool manual,bool share) override {
        Profile old=profiles[0]; uint8_t mask=contacts.autoAdd;
        profiles[0].shareLocation=share;
        contacts.autoAdd=manual?(mask&1):((mask&1)|0x1e);
        if (!saveProfiles(profiles) || !saveContacts(contacts)) {
            profiles[0]=old; contacts.autoAdd=mask;
            saveProfiles(profiles); saveContacts(contacts); return false;
        }
        return true;
    }
    bool setAutoAdd(uint8_t mask,uint8_t hops) override {
        if ((mask&~0x1f) || hops>64) return false;
        uint8_t a=contacts.autoAdd,h=contacts.maxHops; contacts.autoAdd=mask; contacts.maxHops=hops;
        if (!saveContacts(contacts)) { contacts.autoAdd=a; contacts.maxHops=h; return false; }
        return true;
    }
    uint16_t batteryMv() override {
        uint32_t sum=0; for (unsigned i=0;i<8;++i) sum+=analogReadMilliVolts(4);
        return uint16_t(2.037f*(sum/8));
    }
    uint32_t uptime() override { return millis()/1000u; }
    uint32_t clock() override { time_t t=time(nullptr); return t>=1700000000 ? uint32_t(t) : 0; }
    bool setClock(uint32_t t) override {
        if (t<1700000000 || (clock() && t<clock())) return false;
        timeval tv{time_t(t),0}; return settimeofday(&tv,nullptr)==0;
    }
    bool advertise(bool flood) override {
        if (transmitting || !bleEnabled() || ui.tuned!=Network::MeshCore || !profiles[0].txEnabled) return false;
        Network old=ui.selected; ui.selected=Network::MeshCore; sendAdvert(flood); ui.selected=old;
        return transmitting;
    }
    bool channel(unsigned i,char (&name)[RoomNameSize],ChannelKey& key) override {
        if (i>=MaxRooms) return false;
        name[0]=0; key={};
        if (i<rooms[0].count) {
            if (!keyReady[0][i] || channelKeys[0][i].len!=16) return false;
            snprintf(name,sizeof name,"%s",rooms[0].names[i]); key=channelKeys[0][i];
        }
        return true;
    }
    bool setChannel(unsigned i,const char* name,const ChannelKey& key) override {
        if (transmitting || i>=MaxRooms || i>rooms[0].count) return false;
        RoomList old=rooms[0];
        if (!*name) {
            if (i>=old.count || i+1!=old.count || !rooms[0].remove(i)) return false;
            if (!saveRooms(rooms)) { rooms[0]=old; return false; }
            removeKey(Network::MeshCore,old.names[i]); removeChat(Network::MeshCore,old.names[i]);
            channelKeys[0][i]={}; keyReady[0][i]=false;
            if (ui.selected==Network::MeshCore && (ui.page==Page::Room || ui.page==Page::ChannelConfig)) ui.page=Page::Chats;
            return true;
        }
        if (key.len!=16) return false;
        bool nonzero=false; for (unsigned j=0;j<16;++j) nonzero |= key.bytes[j]!=0;
        if (!nonzero) return false;
        // Preserve slot indices. Renaming an existing slot is supported.
        if (i<old.count) {
            for (unsigned j=0;j<old.count;++j) if (j!=i && !strcmp(old.names[j],name)) return false;
            if (strlen(name)>=RoomNameSize || !*name) return false;
            RoomList check{}; if (!check.add(name)) return false;
            snprintf(rooms[0].names[i],RoomNameSize,"%s",name);
        } else if (!rooms[0].add(name)) return false;
        if (!saveKey(Network::MeshCore,name,key) || !saveRooms(rooms)) { rooms[0]=old; return false; }
        if (i<old.count && strcmp(old.names[i],name)) {
            RoomChat chat{}; if (loadChat(Network::MeshCore,old.names[i],chat)) saveChat(Network::MeshCore,name,chat);
            removeKey(Network::MeshCore,old.names[i]); removeChat(Network::MeshCore,old.names[i]);
        }
        channelKeys[0][i]=key; keyReady[0][i]=true; return true;
    }
    bool sendChannel(unsigned i,uint32_t timestamp,const char* text) override {
        if (transmitting || !receiving || ui.tuned!=Network::MeshCore || !profiles[0].txEnabled ||
            i>=rooms[0].count || !keyReady[0][i] || !timestamp || !text || strlen(text)>=MessageSize) return false;
        uint8_t packet[256]; size_t len=0;
        if (!encodeCoreText(channelKeys[0][i],profiles[0].name,text,timestamp,packet,sizeof packet,len)) return false;
        radio.standby(); receiving=false; scanHolding=false;
        if (radio.startTransmit(packet,len)!=RADIOLIB_ERR_NONE) { tune(Network::MeshCore,millis()); return false; }
        txNetwork=Network::MeshCore; txIsAdvert=false; transmitting=true; txStarted=millis();
        txLimit=uint32_t(radio.getTimeOnAir(len)/1000u)+3000u;
        snprintf(txRoom,sizeof txRoom,"%s",rooms[0].names[i]); snprintf(txText,sizeof txText,"%s",text);
        snprintf(txNotice,sizeof txNotice,"Transmitting from companion"); return true;
    }
    bool popMessage(CompanionFrame& f) override {
        if (!pendingCount) return false;
        f=pendingFrames[pendingHead]; pendingHead=(pendingHead+1)%16; --pendingCount; return true;
    }
} companion;

}
void setup() {
    Serial.begin(115200);
    pinMode(Power, OUTPUT); digitalWrite(Power, HIGH); delay(120);
    loadSettings(device, radios); loadProfiles(profiles); loadContacts(contacts); ui.scanning = device.scan;
    setBrightness(device.brightness);
    pinMode(39,OUTPUT); digitalWrite(39,HIGH); // SD shares SPI with display and radio
    pinMode(DisplayCs, OUTPUT); digitalWrite(DisplayCs, HIGH);
    pinMode(RadioCs, OUTPUT); digitalWrite(RadioCs, HIGH);
    SPI.begin(Sck, Miso, Mosi, RadioCs);
    lcd.init(240, 320); lcd.setRotation(3);
    if (!screen.begin(lcd)) Serial.println("[display] framebuffer unavailable; direct drawing fallback");
    screen.setTextWrap(false);
    // Start the native splash as soon as the LCD is available. The dashboard
    // framebuffer remains untouched until playback ends.
    if (splashInProgress==SplashMarker) {
        splashInProgress=0;
        Serial.println("[splash] previous playback interrupted; skipping");
    } else {
        splashInProgress=SplashMarker;
        if (!bootSplash.begin(lcd)) splashInProgress=0;
    }
    cardCanvas = new GFXcanvas16(148, 98);
    rowCanvas = new GFXcanvas16(304, RowHeight);
    fieldCanvas = new GFXcanvas16(304, 50);
    loadRooms(rooms);
    bootSplash.tick(millis());
    for (unsigned n = 0; n < 2; ++n)
        for (unsigned i = 0; i < rooms[n].count; ++i)
            keyReady[n][i] = loadKey(n == 0 ? Network::MeshCore : Network::Meshtastic, rooms[n].names[i], channelKeys[n][i]);
    Wire.begin(TouchSda, TouchScl); Wire.setClock(400000); Wire.setTimeOut(20);
    #if FORGE_TDECK_KEYS
    beginTDeckKeys();
    #endif
    for (uint8_t addr : {uint8_t(0x5D), uint8_t(0x14)}) {
        touchAddr = addr; uint8_t id[3];
        if (touchRead(0x8140, id, 3) && id[0] == '9' && id[1] == '1' && id[2] == '1') break;
        touchAddr = 0;
    }
    Preferences gpsPrefs;
    unsigned savedGpsMode=0;
    if (gpsPrefs.begin("forge-gps",true)) { savedGpsMode=gpsPrefs.getUChar("mode",0); gpsPrefs.end(); }
    restartGps(savedGpsMode);
    bootSplash.tick(millis());
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    if (device.wifi) setWifi(true);
    if (device.bluetooth && !setBluetooth(true)) device.bluetooth = false;
    ui.scanning=device.scan && !bleConnected();
    initRadio();
    bootSplash.tick(millis());
    lastInteraction = millis();
    bootSplash.startupReady();
    if (!bootSplash.active()) { splashInProgress=0; draw(millis()); }
}
void loop() {
    uint32_t now = millis();
    serviceWifi();
    static bool wasConnected=false;
    bool connected=bleConnected();
    if (connected!=wasConnected) {
        ui.scanning=device.scan && !connected;
        if (!connected && !transmitting) txNotice[0]=0;
        if (connected && ui.selected==Network::Meshtastic && ui.page!=Page::Dashboard) ui.home();
        if (!sleeping && !down) draw(now);
    }
    // A connection can arrive during a transmission. Acquire MeshCore once
    // that transmission finishes rather than retuning mid-packet.
    if (connected && !transmitting && radioReady && ui.tuned!=Network::MeshCore)
        tune(Network::MeshCore,now);
    pollGps(now); pollRadio(now);
    if (connected && !wasConnected && pendingCount) {
        CompanionFrame tick{}; tick.len=1; tick.bytes[0]=0x83; bleQueue(tick);
    }
    wasConnected=connected;
    if (!connected || (ui.tuned==Network::MeshCore && !transmitting)) bleService(companion);
    if (bootSplash.active()) {
        // Keep radio, GPS and BLE serviced during playback. Any input skips.
        bool skip=false;
        #if FORGE_TDECK_KEYS
        serviceTDeckKeyboardBacklight();
        skip=readTDeckKey()!=0;
        #endif
        int sx=0,sy=0;
        if (touchPoint(sx,sy)==1) { skip=true; touchConsumed=true; down=true; }
        if (skip) bootSplash.cancel();
        else bootSplash.tick(millis());
        if (!bootSplash.active()) { splashInProgress=0; lastInteraction=millis(); draw(millis()); }
        delay(2);
        return;
    }

    if (txNoticeDirty && !down && !sleeping) {
        txNoticeDirty = false;
        if (ui.page == Page::Room || ui.page == Page::Advertise) draw(now);
    }
    if (uint32_t(now - lastPoll) >= 20) {
        lastPoll = now; int x, y;
        #if FORGE_TDECK_KEYS
        serviceTDeckKeyboardBacklight();
        int key = readTDeckKey();
        if (key) {
            lastInteraction = now;
            if (sleeping) {
                sleeping=false; setBrightness(device.brightness);
                #if FORGE_TDECK_KEYS
                setTDeckKeyboardBacklight(127);
                #endif
            }
            else if (!down) physicalKey(key);
        }
        #endif
        int pressed = touchPoint(x, y);
        if (pressed == 1) {
            lastInteraction = now;
            if (!down) {
                down = true; touchX = x; touchY = dragY = y; dragScroll = scrollY;
                dragging = false; touchConsumed = sleeping || transmitting;
                if (sleeping) {
                sleeping=false; setBrightness(device.brightness);
                #if FORGE_TDECK_KEYS
                setTDeckKeyboardBacklight(127);
                #endif
            }
            } else if (!touchConsumed && hasList() && touchY >= ListTop && touchY < ListBottom) {
                if (abs(y - dragY) > 7) dragging = true;
                if (dragging) {
                    int next = listDragOffset(dragScroll, dragY, y, listCount());
                    if (next != scrollY) {
                        scrollY = next;
                        if (uint32_t(now - lastDragDraw) >= 35) { drawList(); lastDragDraw = now; }
                    }
                }
            }
        } else if (pressed == 0 && down) {
            down = false;
            if (!touchConsumed && !dragging) tap(touchX, touchY, now);
            else if (dragging) drawList();
            dragging = false;
        }
    }
    if (!sleeping && device.timeout && uint32_t(now - lastInteraction) >= uint32_t(device.timeout) * 1000u) {
        sleeping=true; setBrightness(0);
        #if FORGE_TDECK_KEYS
        setTDeckKeyboardBacklight(0);
        #endif
    }
    if (uint32_t(now - lastRefresh) >= 1000) {
        lastRefresh = now;
        if (ui.page == Page::WifiJoin && wifiJoinState() != lastJoinState) {
            lastJoinState = wifiJoinState();
            if (lastJoinState == JoinState::Connected) { device.wifi = true; persist(); }
            if (!sleeping) draw(now);
        }
        if (!sleeping && !down && ui.page == Page::Scan) drawScanStatus(now);
        if (ui.page == Page::WifiScan && !sleeping && !down && wifiScanCount() != lastWifiCount) {
            lastWifiCount = wifiScanCount(); drawList();
        }
        if (ui.page == Page::Settings && !sleeping && strcmp(lastWifi, wifiState()) != 0) drawMenu();
        for (unsigned i = 0; i < 2; ++i) {
            if (ui.samples[i].valid && !fresh(ui.samples[i], now)) {
                ui.samples[i].valid = false; cardDirty[i] = true;
            }
            if (channelAt[i] && uint32_t(now - channelAt[i]) >= 10000u) {
                channelAt[i] = 0; cardDirty[i] = true;
            }
            if (ui.page == Page::Dashboard && cardDirty[i] && !sleeping) {
                card(i == 0 ? Network::MeshCore : Network::Meshtastic, i == 0 ? 8 : 164, now);
                cardDirty[i] = false;
            }
        }
        if (ui.gps.valid && uint32_t(now - ui.gps.at) >= 15000u) { ui.gps.valid = false; gpsDirty = true; }
        if (ui.page == Page::GpsStatus && !sleeping && !down) draw(now);
        if (ui.page == Page::Dashboard && gpsDirty && !sleeping) { gpsCard(now); gpsDirty = false; }
    }
    delay(2);
}
