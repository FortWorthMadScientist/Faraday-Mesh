#pragma once
#include "forge/Companion.h"
namespace forge {
// BLE callbacks only move frames through queues. Radio work remains on the main loop.
bool bleEnable(bool enabled);
bool bleEnabled();
bool bleConnected();
// Pause advertising while the single radio is reserved for Meshtastic.
void bleSetAvailable(bool available);
uint32_t blePin();
bool bleQueue(const CompanionFrame&);
void bleService(CompanionHost&);
}
