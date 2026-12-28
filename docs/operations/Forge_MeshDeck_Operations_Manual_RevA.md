# Forge MeshDeck Operations Manual
## Revision A · Illustrated design edition

**Status** — Planned interface. These are 320 × 240 screen concepts for the T-Deck and T-Deck Plus. They are not photographs or verified firmware screenshots. Replace them with actual captures as each feature passes hardware testing.

**Related** — [Design specification](../design/Forge_MeshDeck_Design_Specification_RevA.md)

## Contents

1. [Controls](#1-controls)
2. [Home dashboards](#2-home-dashboards)
3. [Signal colors](#3-signal-colors)
4. [Network profiles](#4-network-profiles)
5. [Messages](#5-messages)
6. [Map](#6-map)
7. [Tools](#7-tools)
8. [Settings](#8-settings)
9. [Backup and restore](#9-backup-and-restore)
10. [Firmware updates](#10-firmware-updates)
11. [Maintaining this manual](#11-maintaining-this-manual)

## 1. Controls

| Control | Home screen | Inside a screen |
|---|---|---|
| Touch | Tap a shortcut | Select a visible item |
| Trackball roll | Move focus | Scroll or move focus |
| Trackball press | Select focused item | Select, or open quick replies in chat |
| Enter | Select | Select or send |
| Backspace | Return where applicable | Back, or delete while typing |
| M / P / C / T / N / S | Messages / Map / Nodes / Tools / Network / Settings | Normal typing in text fields |

The examples below show the Dark theme. Use Settings → Display for Daylight
and Night Vision when those features are available.

## 2. Home dashboards

The home screen keeps the active network and battery visible. Six shortcuts
lead to Messages, Map, Nodes, Tools, Network and Settings. Select a layout in
Settings → Display → Dashboard Layout.

### Radio

![Radio dashboard](screens/dashboard-radio.svg)

The default view shows the active profile, modem settings and signal readings.
RX/TX counts and the last-heard node help confirm activity.

### Field

![Field dashboard](screens/dashboard-field.svg)

Use this view for GPS fix, position, battery and map access. GPS coordinates
shown here are sample data. Position sharing defaults to Private.

### Messaging

![Messaging dashboard](screens/dashboard-messaging.svg)

Use this view for recent conversations and unread counts. Open Messages to
see the full list.

## 3. Signal colors

Each metric has its own quality label. One can be good while the other is bad.

| State | Appearance |
|---|---|
| Good | Green text |
| Marginal | Yellow text |
| Bad | Dark red text on a light red box |
| Stale or unavailable | Gray text with an explicit status |

![Marginal readings](screens/signal-marginal.svg)

![Bad readings](screens/signal-bad.svg)

RSSI is shown in dBm and SNR in dB. Thresholds are still being calibrated
against the active modem settings. These example numbers do not define
universal limits. A stale reading means no recent sample is available.

## 4. Network profiles

![Network profile picker](screens/network-picker.svg)

1. Tap Network or press N from home.
2. Select the desired profile and activate it.
3. Check the active network and profile on the dashboard.

Only one profile owns the LoRa radio at a time. GPS can suggest matching
profiles, but it never activates one without your selection. If several
profiles match, choose from the list. Later or Dismiss suppresses an
unsolicited suggestion.

### Switching while a message is pending

![Pending acknowledgment warning](screens/switch-warning.svg)

- **Wait** keeps the current network active until acknowledgment or timeout.
- **Switch now** stops retries and marks the message unconfirmed.
- **Cancel** closes the warning and leaves delivery running.

A switch can miss traffic on the inactive network. Check the message state
after switching.

## 5. Messages

![Unified inbox](screens/inbox.svg)

1. Tap Messages or press M from home.
2. Select a channel, DM or room from the recent-activity list.
3. Type a message and press Enter or select Send.

![Conversation with unread divider](screens/chat.svg)

The red NEW line marks the start of unread messages. Press the trackball in
a chat for quick replies and emoji. Select a message to inspect available
delivery, signal and route details. A relayed broadcast and a DM
acknowledgment are different states.

Use per-conversation notifications for All, Mentions only, Silent or Muted,
or follow the global default. Silent keeps visual alerts. Muted keeps unread
counts. Histories stay associated with their network and profile.

## 6. Map

![Offline map layout](screens/map.svg)

1. Tap Map or press P.
2. Pan and zoom to inspect the area. Center on your position when needed.
3. Select a node to view its available details, then return to the map.

Offline tiles come from the SD card. The illustration is a layout sketch,
not a geographic map. Position sharing is configured per profile as Private,
Manual or Periodic. Private is the default.

## 7. Tools

![Tools menu](screens/tools.svg)

Open Tools or press T. The Radio dashboard shows the active modem settings,
signal history and counters. Use Packet monitor for individual events.

![Packet monitor](screens/packet-monitor.svg)

1. Open Packet monitor.
2. Pause the stream to inspect an entry.
3. Filter by packet type or resume the live stream.
4. Export diagnostics to SD when needed.

Available fields depend on the protocol and packet. Ordinary exports must
exclude private keys and credentials. Signal readings refer to the active
profile.

## 8. Settings

![Settings categories](screens/settings.svg)

Open Settings or press S. Scroll with the trackball or touch the category.

| Category | Purpose |
|---|---|
| Network | Profiles, identity and active network |
| Radio | Region, modem settings, power and supported role |
| Messages | Notifications, quick replies and history |
| Map & GPS | GPS, sharing, tiles and units |
| Display | Theme, brightness, timeout and dashboard layout |
| Connectivity | Bluetooth, Wi-Fi and USB |
| Power | Battery and sleep controls |
| Storage | SD card, backup and restore |
| System | Version, updates, startup and restart |

Startup defaults to the last active profile. Settings → System can instead
show the profile picker at boot. Screen sleep should keep the active radio
listening. Full power-off stops reception.

## 9. Backup and restore

![Storage and backup](screens/storage.svg)

Automatic backups save non-secret settings to SD when they change. A manual
full backup can include private identities and channel keys and must be
password encrypted.

1. Open Settings → Storage.
2. Confirm the SD card is available.
3. Select Manual full backup and supply a password.
4. For recovery, select Restore, choose the backup and enter its password.
5. Review the selected backup before applying it.

Keep the password in a safe place. Automatic backups cannot recover private
keys. If the card is missing or a save fails, check storage status before
relying on the backup.

## 10. Firmware updates

![Firmware update screen](screens/updates.svg)

Use USB for initial installation or recovery. For a Wi-Fi update, select a
release channel, check for updates and explicitly select Install. For an
offline update, select the signed image on the SD card.

Stable is the default. Beta and Development require opt-in. Development
builds display a warning. Verify the board target and signature before
installation. Updates should preserve profiles, keys and history. No
automatic installation or reboot is planned.

The update workflow remains a design target until signing, partition
capacity and recovery have passed validation.

## 11. Maintaining this manual

For each implemented screen, record the firmware version, board revision and
test date. Replace the corresponding illustration with a verified capture
when available, retaining the conceptual illustration if useful for comparison.

- Keep screen assets in [screens](screens/).
- Update navigation steps whenever behavior changes.
- Label unfinished features as planned and record known limitations.
- Review screenshots for private keys, credentials and real locations before
  publishing.
- Update the design specification when an agreed requirement changes.

The first hardware test is limited to boot, network switching, persistence,
two-way messaging, the Radio dashboard, signal colors and input navigation.
Other screens remain planned until verified.
