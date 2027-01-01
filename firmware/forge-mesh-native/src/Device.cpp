#include "forge/Device.h"
#include "forge/Ble.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp32-hal-bt.h>
#include <driver/i2s.h>
#include <esp_heap_caps.h>
#include <cmath>
#include <atomic>
#include <cstring>
#include <esp_wifi.h>

namespace forge {
static constexpr int Backlight = 42, LightChannel = 6;
static bool lightReady = false;
void setBrightness(uint8_t percent) {
    if (!lightReady) {
        ledcSetup(LightChannel, 5000, 8);
        ledcAttachPin(Backlight, LightChannel);
        lightReady = true;
    }
    ledcWrite(LightChannel, (uint32_t(percent) * 255) / 100);
}
void loadSettings(DeviceSettings& d, RadioSettings (&r)[2]) {
    Preferences p;
    if (!p.begin("forge-mesh", true)) return;
    d.brightness = constrain(p.getUChar("bright", 80), 10, 100);
    d.volume = constrain(p.getUChar("volume", 40), 0, 100);
    d.timeout = constrain(p.getUShort("timeout", 60), 0, 300);
    d.sound = p.getBool("sound", true);
    d.wifi = p.getBool("wifi", false);
    d.bluetooth = p.getBool("bt", false);
    d.scan = p.getBool("scan", true);
    for (unsigned i = 0; i < 2; ++i) {
        char key[8]; snprintf(key, sizeof key, "radio%u", i);
        snprintf(key, sizeof key, "power%u", i);
        d.txPower[i] = constrain(p.getChar(key, 10), -9, 22);
        snprintf(key, sizeof key, "boost%u", i); d.rxBoost[i] = p.getBool(key, false);
        snprintf(key, sizeof key, "pre%u", i);
        d.preamble[i] = constrain(p.getUShort(key, 8), 8, 64);
        RadioSettings candidate{};
        snprintf(key, sizeof key, "radio%u", i);
        if (p.getBytesLength(key) == sizeof candidate &&
            p.getBytes(key, &candidate, sizeof candidate) == sizeof candidate && validRadio(candidate))
            r[i] = candidate;
    }
    d.mtHops = constrain(p.getUChar("mthops", 3), 0, 7);
    p.end();
}
bool saveSettings(const DeviceSettings& d, const RadioSettings (&r)[2]) {
    Preferences p;
    if (!p.begin("forge-mesh", false)) return false;
    bool ok = p.putUChar("bright", d.brightness) == 1;
    ok &= p.putUChar("volume", d.volume) == 1;
    ok &= p.putUShort("timeout", d.timeout) == 2;
    ok &= p.putBool("sound", d.sound) == 1;
    ok &= p.putBool("wifi", d.wifi) == 1;
    ok &= p.putBool("bt", d.bluetooth) == 1;
    ok &= p.putBool("scan", d.scan) == 1;
    ok &= p.putUChar("mthops", d.mtHops) == 1;
    for (unsigned i = 0; i < 2; ++i) {
        char key[8]; snprintf(key, sizeof key, "power%u", i); ok &= p.putChar(key, d.txPower[i]) == 1;
        snprintf(key, sizeof key, "boost%u", i); ok &= p.putBool(key, d.rxBoost[i]) == 1;
        snprintf(key, sizeof key, "pre%u", i); ok &= p.putUShort(key, d.preamble[i]) == 2;
        snprintf(key, sizeof key, "radio%u", i);
        ok &= p.putBytes(key, &r[i], sizeof r[i]) == sizeof r[i];
    }
    p.end();
    return ok;
}
// The scan worker owns Arduino's scan result storage. The UI only reads our
// bounded copy after the worker publishes its result.
static constexpr unsigned MaxWifi = 24;
static char found[MaxWifi][33]{};
static std::atomic<int> scanCount{-2};
static std::atomic<bool> scanActive{false}, cancelScan{false};
static int pendingMode = -1;
static bool pendingJoin = false;
static char joinSsid[33]{}, joinPass[65]{}, joinMessage[48] = "Idle";
static JoinState joinState = JoinState::Idle;
static uint32_t joinStart = 0;
static std::atomic<unsigned> disconnectReason{0};
static std::atomic<uint32_t> disconnectAt{0};
static bool eventRegistered = false;
static void registerWifiEvents() {
    if (eventRegistered) return;
    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
            disconnectReason.store(info.wifi_sta_disconnected.reason);
            disconnectAt.store(millis());
        }
    });
    eventRegistered = true;
}

void setWifi(bool on) {
    if (scanActive.load()) { cancelScan.store(true); pendingMode = on ? 1 : 0; return; }
    if (on) {
        WiFi.persistent(false);
        if (WiFi.status() == WL_CONNECTED) return;
        if (!WiFi.mode(WIFI_STA)) return;
        Preferences p;
        if (p.begin("forge-wifi", true)) {
            String ssid = p.getString("ssid", "");
            String pass = p.getString("pass", "");
            p.end();
            if (ssid.length()) WiFi.begin(ssid.c_str(), pass.c_str());
        }
    } else {
        WiFi.disconnect(false, false); WiFi.mode(WIFI_OFF);
    }
}
static void beginJoin() {
    registerWifiEvents();
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_STA)) {
        joinState = JoinState::Failed;
        snprintf(joinMessage, sizeof joinMessage, "Wi-Fi could not start");
        return;
    }
    WiFi.disconnect(false, false);
    disconnectReason.store(0); disconnectAt.store(0);
    WiFi.begin(joinSsid, joinPass);
    joinStart = millis();
    joinState = JoinState::Connecting;
    snprintf(joinMessage, sizeof joinMessage, "Connecting...");
}
bool connectWifi(const char* ssid, const char* password) {
    if (!ssid || !password || !strlen(ssid) || strlen(ssid) > 32 || strlen(password) > 64) return false;
    snprintf(joinSsid, sizeof joinSsid, "%s", ssid);
    snprintf(joinPass, sizeof joinPass, "%s", password);
    pendingMode = -1;
    if (scanActive.load()) {
        cancelScan.store(true); pendingJoin = true;
        joinState = JoinState::Connecting;
        snprintf(joinMessage, sizeof joinMessage, "Finishing scan...");
    } else beginJoin();
    return true;
}
JoinState wifiJoinState() { return joinState; }
const char* wifiJoinMessage() { return joinMessage; }
const char* wifiState() {
    if (WiFi.getMode() == WIFI_OFF) return "Off";
    return WiFi.status() == WL_CONNECTED ? "Connected" : "Not connected";
}
static void scanWorker(void*) {
    int n = -2;
    WiFi.persistent(false);
    if (WiFi.mode(WIFI_STA)) {
        delay(120); // allow the station driver to start
        if (!cancelScan.load()) n = WiFi.scanNetworks(false, true, false, 250);
        if (n <= 0 && !cancelScan.load()) {
            if (n < 0) {
                esp_wifi_scan_stop();
                delay(100);
                WiFi.scanComplete();
            }
            WiFi.scanDelete();
            n = WiFi.scanNetworks(false, true, true, 350); // passive fallback
        }
    }
    unsigned copied = 0;
    if (n >= 0 && !cancelScan.load()) {
        for (int i = 0; i < n && copied < MaxWifi; ++i) {
            String ssid = WiFi.SSID(i);
            if (!ssid.length() || ssid.length() > 32) continue;
            snprintf(found[copied++], sizeof found[0], "%s", ssid.c_str());
        }
    }
    WiFi.scanDelete();
    scanCount.store(n < 0 || cancelScan.load() ? -2 : int(copied));
    scanActive.store(false);
    vTaskDelete(nullptr);
}
void startWifiScan() {
    if (scanActive.load()) return;
    cancelScan.store(false); scanCount.store(-1); scanActive.store(true);
    if (xTaskCreate(scanWorker, "forge-wifi-scan", 8192, nullptr, 1, nullptr) != pdPASS) {
        scanActive.store(false); scanCount.store(-2);
    }
}
int wifiScanCount() { return scanCount.load(); }
bool wifiScanSsid(unsigned index, char (&ssid)[33]) {
    int count = scanCount.load();
    if (count < 0 || index >= unsigned(count)) return false;
    snprintf(ssid, sizeof ssid, "%s", found[index]);
    return true;
}
void endWifiScan(bool keepEnabled) {
    if (scanActive.load()) { cancelScan.store(true); pendingMode = keepEnabled ? 1 : 0; }
    else if (!keepEnabled) WiFi.mode(WIFI_OFF);
    scanCount.store(-2);
}
void serviceWifi() {
    if (!scanActive.load()) {
        if (pendingJoin) { pendingJoin = false; beginJoin(); }
        else if (pendingMode >= 0) {
            int mode = pendingMode; pendingMode = -1; setWifi(mode == 1);
        }
    }
    if (joinState != JoinState::Connecting || pendingJoin) return;
    wl_status_t status = WiFi.status();
    if (status == WL_CONNECTED && WiFi.SSID() == joinSsid && uint32_t(millis() - joinStart) >= 500u) {
        joinState = JoinState::Connected;
        snprintf(joinMessage, sizeof joinMessage, "Connected");
        Preferences p;
        if (p.begin("forge-wifi", false)) {
            p.putString("ssid", joinSsid); p.putString("pass", joinPass); p.end();
        }
        memset(joinPass, 0, sizeof joinPass);
    } else {
        uint32_t elapsed = uint32_t(millis() - joinStart);
        unsigned reason = disconnectReason.load();
        bool recentReason = disconnectAt.load() && uint32_t(disconnectAt.load() - joinStart) < 30000u;
        if (elapsed >= 25000u || (elapsed >= 3000u && recentReason &&
            (reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
             reason == WIFI_REASON_NO_AP_FOUND || reason == WIFI_REASON_HANDSHAKE_TIMEOUT))) {
            joinState = elapsed >= 25000u ? JoinState::Timeout : JoinState::Failed;
            const char* message = joinState == JoinState::Timeout ? "Connection timed out" :
                reason == WIFI_REASON_NO_AP_FOUND ? "Network not found" : "Check Wi-Fi password";
            snprintf(joinMessage, sizeof joinMessage, "%s", message);
        }
    }
}
void cancelWifiJoin(bool keepEnabled) {
    pendingJoin = false; joinState = JoinState::Idle;
    memset(joinSsid, 0, sizeof joinSsid); memset(joinPass, 0, sizeof joinPass);
    if (!scanActive.load()) WiFi.disconnect(false, false);
    setWifi(keepEnabled);
}
bool setBluetooth(bool on) { return bleEnable(on); }
bool bluetoothOn() { return bleEnabled(); }
bool playTestTone(uint8_t volume) {
    if (!volume || heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 24000) return false;
    i2s_config_t cfg{};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = 16000;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count = 4; cfg.dma_buf_len = 256;
    cfg.tx_desc_auto_clear = true;
    if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pins{};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = 7; pins.ws_io_num = 5; pins.data_out_num = 6; pins.data_in_num = I2S_PIN_NO_CHANGE;
    bool ok = i2s_set_pin(I2S_NUM_0, &pins) == ESP_OK;
    if (ok) {
        int16_t samples[128];
        for (int block = 0; block < 12; ++block) {
            for (int i = 0; i < 128; ++i) {
                int t = block * 128 + i;
                float fade = fminf(1.f, fminf(t / 128.f, (1535 - t) / 128.f));
                samples[i] = int16_t(sinf(t * 0.31415927f) * 100.f * volume * fade);
            }
            size_t written = 0;
            if (i2s_write(I2S_NUM_0, samples, sizeof samples, &written, pdMS_TO_TICKS(100)) != ESP_OK) {
                ok = false; break;
            }
        }
        delay(70); // let queued DMA samples reach the speaker
        i2s_zero_dma_buffer(I2S_NUM_0);
    }
    i2s_driver_uninstall(I2S_NUM_0);
    return ok;
}
}
