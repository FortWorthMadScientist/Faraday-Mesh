# Forge MeshDeck
## Design Specification · Revision A

**Status** — Approved design direction for engineering evaluation  
**Target** — LilyGO T-Deck and T-Deck Plus  
**Revision date** — 2026-12-28  
**Purpose** — Establish the feature baseline and define the first hardware test.

This document records the decisions made during the design review. Features are
planned unless explicitly identified as existing upstream behavior. The initial
source patch is an unbuilt prototype. A successful firmware build and physical
validation remain outstanding.

## 1. Product intent

Forge MeshDeck is a handheld mesh terminal with a shared interface for MeshCore
and Meshtastic. It should work directly on the T-Deck using its touchscreen,
keyboard and trackball. A phone is optional where a supported companion interface
is available.

Only one network uses the LoRa radio at a time. The operator can switch profiles
without rebooting. The selected profile supplies the protocol, radio parameters,
identity and channels. There is no automatic forwarding between networks.

## 2. Design baseline

| Area | Agreed behavior |
|---|---|
| Network selection | MeshCore or Meshtastic, one active at a time |
| Quick access | Home Network button and `N` from home |
| Profiles | Multiple named profiles per protocol, with independent settings |
| Location suggestions | GPS-assisted suggestions, with operator selection |
| Overlapping areas | Show all matching profiles; selecting one activates its network and profile |
| Pending messages | Offer Wait, Switch now, or Cancel before changing profiles |
| Messages | Unified recent-activity list with channel, DM and room labels |
| Maps | Full-screen offline map with node selection |
| Diagnostics | Live radio dashboard and separate packet monitor |
| Navigation | Touch, home-screen letter shortcuts and trackball navigation |
| Dashboard | Radio, Field and Messaging presets; Radio is the default |
| Themes | Dark, Daylight and Night Vision; Dark is the default |
| Power | Standard controls for display, GPS, Wi-Fi and Bluetooth |
| Backups | Automatic non-secret settings backups plus manual encrypted full backups |
| Updates | USB, manually initiated Wi-Fi and SD-card installation |
| Release channels | Stable, Beta and Development; Stable is the default |
| Startup | Last active profile by default, optional profile picker |
| GPS sharing | Per-profile Private, Manual or Periodic; Private is the default |
| Radio roles | Select supported roles per protocol and profile |

Quiet hours are out of scope. A dedicated repeater interface and T-Deck Pro
support are deferred. Protocol roles depend on the selected implementation.

## 3. Hardware and radio ownership

The initial target is the original T-Deck and T-Deck Plus, with the Plus GPS
used when present. The standard T-Deck may use profiles manually when GPS is
unavailable. External GPS support is a later consideration.

The ESP32-S3 and SX1262 are the assumed hardware foundation. The display,
SD card and radio share bus resources. The board support layer must serialize
SPI access and respect each device's chip select. Confirm actual board
revisions and pin assignments against LilyGO documentation before flashing.

The active protocol owns the radio. Switching must stop new transmissions,
resolve the pending-message decision, release the prior radio configuration,
apply the selected profile and re-arm reception. Surface an error if the new
configuration cannot start. Recovery should restore the previous working
profile where possible.

The inactive protocol must not transmit or receive. Its saved identity, channels
and history remain available for the next activation. A switch can miss
traffic on the inactive network. Do not imply simultaneous reception.

## 4. Navigation and home

The home screen combines a dashboard with six quick-access destinations.

| Destination | Home key | Behavior |
|---|---|---|
| Messages | M | Unified conversation list |
| Map | P | Full-screen offline map |
| Nodes | C | Contacts and last-heard nodes |
| Tools | T | Radio dashboard, packet monitor and diagnostics |
| Network | N | Profile picker and activation |
| Settings | S | Scrollable settings categories |

Touch selects items. Trackball roll moves focus and press selects. Enter
selects or sends. Backspace returns to the previous screen, or deletes text
while editing. In a chat, trackball press opens quick replies and emoji.
Letter shortcuts apply on the home screen and never interrupt text entry.

The active network and battery remain visible on every home layout.

| Dashboard preset | Main content |
|---|---|
| Radio | Profile, frequency, RSSI, SNR, RX/TX counters and activity |
| Field | GPS fix, coordinates, battery, nearby nodes and map access |
| Messaging | Recent conversations, unread counts and compose access |

The three presets are provisional and may be revised after hands-on testing.
Select the default in Settings → Display → Dashboard Layout.

## 5. Signal quality display

Show RSSI in dBm and SNR in dB. Evaluate and color each reading independently.
Keep a text label so a new operator can understand the status without relying
on color alone.

| State | Presentation |
|---|---|
| Good | Green text and Good label |
| Marginal | Yellow text and Marginal label |
| Bad | Dark red text on a light red box and Bad label |
| Stale or unavailable | Gray text and No recent signal or unavailable label |

Thresholds are an engineering calibration item. SNR interpretation depends on
spreading factor and modem settings. RSSI alone does not establish successful
decoding. Use packet metadata from the active radio profile, document the
thresholds, and verify them with bench and field observations. The earlier
preview values were illustrative.

Show the age of the last sample. Do not reuse a prior network's readings after
a switch. A lack of recent packets must not be displayed as a bad signal.

## 6. Messaging

The Messages screen combines channels, direct messages and supported rooms in
one list ordered by most recent activity. Show a type label, unread count and
message preview. Keep history separate by network and profile so messages do
not appear under the wrong identity.

Inside a chat, provide keyboard entry, quick replies, emoji and mentions where
supported. Mark the first unread message with a red NEW divider that remains
visible while reading the conversation. Tap a message to inspect available
timestamps, signal information, delivery state and route details.

Display protocol-appropriate delivery states. Use retries and acknowledgments
where supported by the protocol implementation. Repeater names and hop details
are shown only when the received data supports them. A broadcast heard
relayed is distinct from a direct-message acknowledgment.

Per-conversation notification modes are Global default, All, Mentions only,
Silent and Muted. Silent retains a visual alert without sound. Muted retains
unread counts without an alert. Scheduled quiet hours are excluded.

### Switching with a pending message

Show the destination profile and pending-message warning before switching.

| Action | Behavior |
|---|---|
| Wait | Stay on the current network until acknowledgment or retry timeout |
| Switch now | Stop further retries, mark the message unconfirmed and switch |
| Cancel | Remain on the current profile and let normal delivery continue |

The implementation must distinguish an active transmission from a pending
acknowledgment. Finish or safely stop radio activity before retuning. If a
message times out while waiting, show the result and keep the current profile
until the operator chooses to switch.

## 7. Maps and GPS

Use a full-screen map with small status overlays for the active network and
GPS. Read offline tiles from the SD card. Show the local position and shared
node positions, with distinct markers for roles where the protocol provides
them. Tap a node for details and return to the map. Support pan, zoom, center
on the operator and restoration of the last zoom level.

GPS is also used locally for profile suggestions. Position sharing is per
profile and defaults to Private. Manual sharing requires an explicit action.
Periodic sharing uses a configurable interval and requires opt-in. Do not
send location through profile suggestions or diagnostic exports by default.

## 8. Profiles and activation

A profile stores its name, protocol, node identity, region, frequency, modem
parameters, TX power, channels, keys, supported role and protocol-specific
settings. Each profile also remembers its GPS sharing preference and history
association. Define which settings are shared or duplicated before implementing
profile copies.

Profile actions include Activate, Edit, Duplicate, Export backup and Delete.
Deleting an active profile must require selecting another valid profile first.
Secret-bearing exports require encryption.

Profiles may have no geographic area, a city preset with an adjustable radius,
or a custom center and radius. Allow coordinates to be entered or captured
from GPS. Store areas locally and evaluate them without internet access.

When multiple areas match, show all matching profiles. Selection activates
the chosen protocol and configuration, subject to the pending-message check.
Return to the dashboard and restore the matching history. GPS alone never
changes the active profile. Offer Later or Dismiss for unsolicited suggestions
and suppress repeated prompts after dismissal. Suggestion timing and overlap
handling require field tuning.

## 9. Radio settings and roles

Expose region, frequency, modem preset, bandwidth, spreading factor, coding
rate, TX power and antenna configuration where applicable. Validate values
against the board and selected regional limits before transmitting. A saved
profile does not authorize operation in a region.

MeshCore defaults to Companion. Meshtastic defaults to Client. Additional
supported roles may be selected per profile after protocol compatibility
review. Do not expose a role that the selected implementation cannot support.
Role changes apply when the profile is activated. Dedicated repeater
operation is outside the initial scope.

## 10. Diagnostics

The live radio dashboard shows the active modem configuration, RSSI and SNR
history, RX/TX counters, last-heard node, channel activity and available
airtime statistics. Clearly identify estimated values and unavailable metrics.
Reset or segment counters when the active profile changes.

The packet monitor shows timestamps, protocol, RSSI, SNR and available hop
information. Support pause/resume, filtering by packet type, decoded details
when permitted by the protocol, and SD-card export. Mark raw or encrypted
payloads appropriately. Do not include private keys, channel secrets or
credentials in ordinary diagnostic exports.

## 11. Settings

| Category | Items |
|---|---|
| Network | Active network, identity, profile management |
| Radio | Region, frequency, preset, bandwidth, SF, coding rate, power, supported role |
| Messages | Notifications, quick replies, history, per-chat settings |
| Map & GPS | GPS, position sharing, offline tiles, units, update interval |
| Display | Brightness, timeout, theme, keyboard backlight, home layout |
| Connectivity | Bluetooth, Wi-Fi, USB interface |
| Power | Battery status, power saving, sleep, GPS power control |
| Storage | SD status, message storage, backup, restore |
| System | Version, release channel, updates, clock, startup, restart, factory reset, About |

Only expose controls supported by the hardware and active protocol. Tools
remains a separate home destination for diagnostics. System reset must clearly
describe what will be erased and offer cancellation.

## 12. Power behavior

Support adjustable brightness and screen timeout, GPS power control, and Wi-Fi
and Bluetooth on/off. Screen sleep leaves the active LoRa receiver listening.
Deeper sleep or full power-off may stop reception and must be clearly labeled.
Do not add scheduled quiet hours. Verify wake behavior, battery readings and
radio reception on both target boards.

## 13. Backup and recovery

Automatic SD backups run when profiles or settings change. Include only
non-secret settings. Keep several recent versions and warn if the card is
missing or a save fails. The exact retention count remains to be selected.

Manual full backups include identities, channel keys and credentials only
inside an encrypted file protected by a user-supplied password. Restore
requires the password and integrity verification. Use a vetted authenticated
encryption implementation and a password-based key derivation function.
Avoid storing the password on the SD card. Test interrupted writes, invalid
passwords, corrupted files and recovery from a previous version.

## 14. Firmware updates

USB supports initial installation and recovery. Wi-Fi updates require a
manual check and explicit installation. SD-card updates support offline
installation. Verify a trusted signature and board compatibility before
installing an image. Do not automatically install or reboot.

Stable is the default release channel. Beta and Development require opt-in.
Warn before installing a Development build. Preserve profiles, contacts,
keys and history during supported updates. Use a recovery or alternate
application slot where the flash layout permits. Verify partition capacity,
rollback behavior and trust-key provisioning before enabling OTA or SD
installation. Document USB recovery for failed updates.

## 15. Source foundation and constraints

The evaluation began with these public projects.

| Project | Role |
|---|---|
| [MeshCore](https://github.com/meshcore-dev/MeshCore) | Protocol and companion implementation reference |
| [Meshtastic](https://github.com/meshtastic/firmware) | Official protocol and firmware compatibility reference |
| [WadaMesh](https://github.com/ALLFATHER-BV/wadamesh) | Touch interface and T-Deck integration reference |
| [Squatch Mesh](https://squatchmesh.com/) | Messaging, maps, tools and interaction inspiration |
| [SquachWatch](https://github.com/skizzophrenic/SquachWatch-CYD) | Embedded UI and radio integration reference |
| [Scooby Deck](https://github.com/5c00byD00/scooby-deck) | Initial single-radio dual-protocol source candidate |

The earlier prototype patch targets Scooby Deck commit `4f3a056`. It narrows
the mode selector to one network and retains upstream radio switching
mechanisms. Host-side mode mapping tests passed. A PlatformIO dependency
download returned HTTP 403 before the full build completed. No physical
T-Deck test or successful firmware image has been produced.

The candidate uses an upstream Meshtastic client implementation. Full official
Meshtastic feature parity is unverified. Review message encoding, encryption,
DM acknowledgments, interoperability and supported roles against known-good
nodes. Review upstream licenses, notices and dependency obligations before
redistributing a derivative. Keep required attribution.

The prototype does not yet implement the complete profile manager, dashboard,
backups or update system described here. Select a source foundation only after
building it and examining protocol integration and maintenance costs.

## 16. First hardware test scope

The first test image should establish a small working baseline.

1. Reproduce a build for the T-Deck target and record dependency versions.
2. Boot reliably on the target board with a recovery image available.
3. Switch between MeshCore and Meshtastic without rebooting.
4. Verify two-way messages against known-good nodes on each network.
5. Preserve each network's identity and radio settings across switches and reboot.
6. Display the Radio dashboard and signal quality colors using real measurements.
7. Verify touch, keyboard and trackball navigation.

Profiles with GPS suggestions, full offline maps, advanced diagnostics,
all themes and update distribution follow the initial radio test. Implement
features in increments after the core passes validation.

## 17. Acceptance tests

| Test | Pass condition |
|---|---|
| Build | Target builds from pinned sources with recorded commands |
| Boot | Device boots repeatedly without a reset loop |
| Switching | Selected network receives and transmits; inactive network does neither |
| Interoperability | Known-good MeshCore and Meshtastic peers exchange messages in both directions |
| Pending DM | Wait, Switch now and Cancel produce the documented outcomes |
| Persistence | Reboot and repeated switching preserve identities, channels and history |
| Signal display | Each reading changes color and label independently; stale values turn gray |
| Input | Touch, keyboard and trackball work without shortcut interference in text entry |
| Sleep | Screen timeout preserves active reception and wake restores the UI |
| Recovery | A known-good image can be restored without unexpected data loss |
| Profiles | Matching areas are suggested locally; activation requires selection |
| Backup | Automatic files contain no secrets; encrypted manual backups restore correctly |
| Updates | Wrong-board, corrupt and untrusted images are rejected before installation |

Record board revision, firmware commit, network settings, test peer versions,
timestamps and observed failures. Test switching during reception, transmission,
pending acknowledgments and screen sleep. Capture serial logs without secrets.

## 18. Open engineering decisions

- Confirm target board revision, flash layout and available storage.
- Validate the source candidate and establish a reproducible build.
- Determine supported protocol roles and per-profile identity boundaries.
- Calibrate RSSI/SNR thresholds and stale-data timing.
- Define offline tile format, storage limits and map import workflow.
- Select backup retention, encryption implementation and recovery procedures.
- Define update signing, release hosting, rollback and key rotation.
- Confirm GPS suggestion cooldown and location accuracy handling.

## 19. Reference material

- [LilyGO T-Deck hardware documentation](https://github.com/Xinyuan-LilyGO/documentation/tree/master/en/products/t-deck-series)
- [Meshtastic device UI](https://github.com/meshtastic/device-ui)
- [Squatch Mesh features](https://squatchmesh.com/features)
- [Scooby Deck source](https://github.com/5c00byD00/scooby-deck)

This revision records the design review. Changes to approved behavior should
be recorded in a subsequent revision alongside validation results.
