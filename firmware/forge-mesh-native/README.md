# Forge Mesh

Standalone T-Deck firmware with an original Forge interface. WadaMesh and
Squatch Mesh informed the design. Their application code is not linked.

## Rev 8

The T-Deck build uses the physical keyboard for text entry. Type in Wi-Fi,
channel, key and message screens. Enter confirms, Backspace deletes and the
on-screen Cancel/Done/Send buttons remain available. The keyboard backlight
starts at medium brightness and the controller can toggle it with Alt+B.

The touch keyboard remains in the source. Set `FORGE_TOUCH_KEYBOARD=1` to
show it for another device. Set `FORGE_TDECK_KEYS=0` to disable T-Deck I2C
keyboard polling. The T-Deck driver uses the controller's ASCII mode at
I2C address 0x55 on the shared touch bus. Physical hardware validation is
still required.

## Rev 7

MeshCore Add channel offers Create private, Join private, Join #channel and
Join Public. Private creation generates a random 16-byte key. Open the
channel, select Channel and tap Show key to share its hex key securely.
Hashtag names are normalized to lowercase without whitespace before hashing.
Existing hashtag channels can use Derive # key in Channel settings.
See [On-air tests](docs/ON_AIR_TESTS.md) for setup and limitations.

## Rev 6

Experimental encrypted channel text send/receive for MeshCore and Meshtastic.
Configure each room's channel key before composing. See
[On-air tests](docs/ON_AIR_TESTS.md) for setup and limitations. This release
has no direct messages, node advertisements, routing or delivery receipts.
Hardware interoperability is unverified.

## Rev 5

- Disable text wrapping on the radio cards to prevent labels spilling onto
  the next line. Channel RSSI now uses the RSSI strength color scale too.
  Channel RSSI measures ambient energy and does not identify a peer. Packet
  SNR remains unavailable until a valid frame is received.
- The touch keyboard always shows a number row, including for Wi-Fi passwords.
- Open a room and tap Compose to save a local message. Each room keeps its
  latest four messages in NVS. These messages are local only. No MeshCore or
  Meshtastic protocol adapter is connected, so messages are not transmitted.

## Rev 4

- Both network cards color packet RSSI and SNR independently. Green means
  good, yellow marginal and dark red on pale red poor. Stale or unavailable
  measurements remain neutral.
- Wi-Fi discovery runs in a background task with a passive fallback. Joining
  shows connection status, supports retry and saves successful credentials in
  the `forge-wifi` NVS namespace. Credentials are not encrypted by this app.
  Use a 2.4 GHz network. Wi-Fi and radio behavior still need device testing.

## Rev 3

- Swipe vertically through device settings, network settings, rooms and
  Wi-Fi discovery. Tap a row to select it.
- The interface uses proportional FreeSans fonts with larger bold headings.
- Radio scan status shows the current profile, channel RSSI, retune count,
  received frame count and radio status. Pause, resume or retry the radio
  from the status screen.
- The scanner holds reception after a detected LoRa preamble for a bounded
  time. Channel RSSI is ambient energy and cannot identify a network. Packet
  SNR is only shown after a valid received frame.
- Device settings includes asynchronous Wi-Fi discovery and manual setup.
- Each network has its own list of up to 16 locally saved room names. Open a
  network, tap Add room, enter a name and select Done. Tap a room to open it
  or remove its local name.

## Limits

The single SX1262 alternates receive profiles about once per second when
automatic scanning is enabled. It can miss packets while tuned elsewhere.
A preamble can also be noise. The scan does not discover nodes or identify
protocols. Verify the example frequency, bandwidth, spreading factor, coding
rate and sync word against the local network.

Room names and channel keys are stored locally. Rev 6 supports channel text
only. Full node management and other packet types remain unimplemented.
Bluetooth enables the controller only. Hardware behavior requires testing on
a physical T-Deck.

## Build

    pio run -e tdeck

The application image is `.pio/build/tdeck/firmware.bin`. Use an available
Launcher application slot. Keep your working firmware and back up SD data.
Do not install the bootloader or partition table into an app slot.

The target is the original T-Deck with GT911 touch. Other revisions need
separate pin validation. Wi-Fi credentials are stored by the ESP32 Wi-Fi
driver. Settings and room names are saved in NVS.

## Host tests

    mkdir -p .build
    g++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/Dashboard.cpp src/Settings.cpp test/test_dashboard.cpp -o .build/test_dashboard
    .build/test_dashboard
    g++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/Rooms.cpp test/test_rooms.cpp -o .build/test_rooms
    .build/test_rooms

Protocol tests require OpenSSL development headers on the host

    g++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/Protocol.cpp test/test_protocol.cpp -lcrypto -o .build/test_protocol
    .build/test_protocol

## Dependencies

Arduino ESP32, Adafruit GFX, Adafruit ST7735/ST7789 and RadioLib are installed
by PlatformIO. Their respective licenses and notices apply.

## Rev 9 clock, radio and advertising

Device settings → Clock / UTC accepts 14 digits from the T-Deck keyboard in
YYYYMMDDHHMMSS format. Enter saves UTC to the system clock. Wi-Fi SNTP and a
valid GPS fix can also set time. Manual time is lost on a cold power cycle.

Network settings → Advanced radio exposes TX power, preamble length and RX
boosted gain independently per network. Reset RX gain cycles the gain register
and restarts reception with the saved setting. This is a gain reset, and its
effect on the reported RX issue needs hardware verification. Meshtastic also
has a hop limit. Frequency, bandwidth, spreading factor, coding rate and sync
word remain in network settings. Check local RF rules and antenna limits before
transmitting, especially after changing power.

From the room list, Advertise opens Flood and Zero hop. MeshCore sends a signed
chat-node advertisement using a persistent Forge identity stored in NVS.
Meshtastic sends a NodeInfo broadcast on the first configured channel using
the configured hop limit or zero. No GPS position is included. Transmission
status confirms local radio completion only. Peer reception and actual
intermediate hops require other nodes. Received text shows the hop count from
the packet header when available. Outbound MeshCore hop count is unknown until
a receiver observes the packet. Meshtastic displays its configured hop limit
at send time.

Backspace or Escape goes back on non-entry screens. In text entry Backspace
deletes a character and Escape cancels. The room footer has bounded buttons.
The existing app image is for the original T-Deck target. Test interoperability
with a known-good peer before relying on messages or advertisements.

MeshCore packet layout was checked against
https://github.com/meshcore-dev/MeshCore/blob/main/src/Mesh.cpp and
https://github.com/meshcore-dev/MeshCore/blob/main/src/helpers/AdvertDataHelpers.h .
Meshtastic User fields follow
https://github.com/meshtastic/protobufs/blob/master/meshtastic/mesh.proto .
The bundled orlp Ed25519 implementation retains its license in
lib/ed25519/license.txt.

## Rev 10 — Bluetooth and network settings

See [Bluetooth and settings](docs/REV10_BLUETOOTH_SETTINGS.md) for pairing,
implemented commands, limitations and an on-air test checklist. The MeshCore
BLE bridge is experimental and requires phone/device validation. Bluetooth
holds the single radio on MeshCore until disabled.

## Rev 11 — GPS

Corrected T-Deck Plus UART mapping, automatic 9600/38400 baud discovery,
GGA/RMC fixes and a tappable GPS diagnostic screen. See
[GPS testing](docs/REV11_GPS.md). Physical GPS verification remains pending.

## Rev 12 — Bluetooth, history and sleep

See [Rev 12 fixes and test checklist](docs/REV12_FIXES.md).
