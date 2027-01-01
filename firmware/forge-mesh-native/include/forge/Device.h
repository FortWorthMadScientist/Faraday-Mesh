#pragma once
#include "forge/Settings.h"
namespace forge {
void loadSettings(DeviceSettings& device, RadioSettings (&radios)[2]);
bool saveSettings(const DeviceSettings& device, const RadioSettings (&radios)[2]);
void setBrightness(uint8_t percent);
void setWifi(bool on);
bool connectWifi(const char* ssid, const char* password);
enum class JoinState : uint8_t { Idle, Connecting, Connected, Failed, Timeout };
JoinState wifiJoinState();
const char* wifiJoinMessage();
void serviceWifi();
void cancelWifiJoin(bool keepEnabled);
const char* wifiState();
void startWifiScan();
int wifiScanCount(); // -1 scanning, -2 failed
bool wifiScanSsid(unsigned index, char (&ssid)[33]);
void endWifiScan(bool keepEnabled);
bool setBluetooth(bool on);
bool bluetoothOn();
bool playTestTone(uint8_t volume);
}
