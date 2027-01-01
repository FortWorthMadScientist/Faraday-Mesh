# Forge Mesh Rev 10 — Bluetooth and settings

## Installation and pairing

1. Keep the working Rev 9 image on the SD card as a fallback. Copy
   `Forge_Mesh_BLE_Settings_Rev10.bin` to the card and launch it with Launcher
   as an application image. Do not install bootloader or partition images.
2. Open Settings, enable Bluetooth controller, then open Bluetooth pairing PIN.
3. In the stock MeshCore companion app choose Bluetooth and select
   MeshCore-Forge followed by the device suffix. Enter the six-digit PIN when
   prompted. Pair in the app if it supports in-app pairing.
4. Bluetooth reserves the one LoRa radio for MeshCore. Turn Bluetooth off to
   select Meshtastic or resume dual-profile scanning. Bluetooth stays enabled
   across reboot if saved on. The PIN is generated once and stored in NVS.

The BLE service uses Nordic UART UUIDs and MeshCore binary companion frames.
The client must negotiate a sufficiently large ATT MTU for contact records
(151 bytes or greater). Pairing and app interoperability need verification on
an actual T-Deck and phone. If pairing fails, remove the old Bluetooth bond
on the phone, restart the device and retry. Keep the PIN private.

## Available settings

Each network has its own saved RF frequency, bandwidth, spreading factor,
coding rate, sync word, transmit power, preamble, RX boost, RX reset and
transmit enable. Meshtastic also has modem presets and hop limit. Names are
independent, including the Meshtastic short name. MeshCore exposes location
sharing, contacts, automatic contact addition and contact hop limit.
Network settings apply to that network's profile. Advanced settings contain
radio tuning and RX reset. The clock is set in device settings or via Wi-Fi/GPS.

The MeshCore companion bridge implements self information, device query,
clock, name, radio parameters and power, channel reads/writes, channel text
send/receive, advertisements, verified contact discovery/list/removal,
auto-add configuration and basic battery/uptime. It rejects unsupported
commands and private-key export/import. Channel slots must be contiguous.
The phone cannot change unsupported settings via this bridge.

## Remaining compatibility gaps

This is an experimental implementation. It does not yet implement MeshCore
direct messages, acknowledgments and delivery confirmation, full path
management, telemetry, login, scoped flooding, multi-ACK or private-key
migration. Contact storage is limited to 32 entries. The stock app may display
controls for unsupported commands. An OK after sending means queued for radio
transmission, not confirmed delivery.

Meshtastic channel text and node announcements are supported. Full Meshtastic
node database, roles, routing/rebroadcast policy, automatic regional slot
selection, PKI/direct messages, device modules and a Meshtastic phone
companion transport remain unimplemented. The frequency must be set explicitly
for the local network. Verify actual modem settings and legal operating
limits before transmitting.

## Suggested bench check

With a known-good MeshCore peer, pair the phone, read self information, change
a harmless node name, reload the channel list and send a channel message in
both directions. Check that a peer advertisement adds a verified contact.
Disable BLE, switch to Meshtastic, check its saved RF parameters and send a
channel message to a known-good Meshtastic peer. Confirm the settings persist
through a reboot. Do not infer successful delivery from a TX counter alone.
