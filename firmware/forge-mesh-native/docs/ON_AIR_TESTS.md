# Rev 6 channel text field test

This is an experimental channel-text implementation. It sends only when
Send is tapped. It does not implement a full MeshCore or Meshtastic node.
There is no advert/node-info exchange, direct messaging, routing/relay,
acknowledgement, retry or delivery confirmation. A radio TX-done indication
only means the local radio finished transmitting. Test with nearby known-good
nodes first. Do not assume interoperability from a successful build.

## Before transmitting

1. Back up your Launcher setup and keep Rev 5 available for recovery.
2. Set each network's frequency, bandwidth, spreading factor, coding rate and
   sync word to match the known-good peer. Match the legal regional settings
   and applicable power/duty-cycle limits. The firmware starts at 10 dBm.
   The example defaults are not automatically selected for your region.
3. Create a room on the appropriate network. For Meshtastic, use the exact
   channel name, including case, and its full 16- or 32-byte key in hex or
   Base64. Public key selects the public default PSK for that name.
   For MeshCore, enter the channel key in hex or Base64, or use a room name
   beginning with # and select Use #name to derive a hashtag key.
4. Channel keys are stored in the device's NVS without app-level encryption.
   Use a disposable test channel key. Never post keys in screenshots or logs.
5. MeshCore sends require a valid UTC clock. The firmware attempts NTP over
   Wi-Fi and can set the clock from a valid GPS RMC fix. Wait for a time
   source before sending. A clock-required notice means neither succeeded.

## Test

1. Tap the network card, open the room and tap Channel. Configure the key.
2. Tap Back, Compose, enter a short message and tap Send. Check the local
   TX status and independently confirm reception on the peer.
3. Send a reply from the peer. Keep Forge on the same network and check that
   the reply appears in the room with packet RSSI/SNR on the dashboard.
4. Repeat with the other network, then return to the dashboard and check
   scanning. A single radio misses traffic while tuned to the other profile.
5. Reboot and check room names and keys persist. Record the peer firmware
   versions, radio parameters, observed status and any failures without keys.

If neither side receives a message, verify the exact modem settings and key.
The channel RSSI reading measures ambient energy. Packet RSSI/SNR appears only
for frames decoded by the configured channel-text codec. Meshtastic channel
CTR encryption does not authenticate messages. MeshCore group text has a
short MAC and is not a verified sender identity.

## Protocol references

- https://github.com/meshcore-dev/MeshCore/blob/main/src/Packet.h
- https://github.com/meshcore-dev/MeshCore/blob/main/src/Utils.cpp
- https://github.com/meshcore-dev/MeshCore/blob/main/src/helpers/BaseChatMesh.cpp
- https://github.com/meshtastic/firmware/blob/develop/src/mesh/CryptoEngine.cpp
- https://github.com/meshtastic/firmware/blob/develop/src/mesh/RadioInterface.h
- https://meshtastic.org/docs/overview/encryption/

The Forge codecs are a limited implementation based on the wire formats.
WadaMesh application code is not linked.

## Rev 7 MeshCore channel setup

- Open MeshCore, then Add channel.
- Create private generates a fresh random 16-byte key. Open the channel,
  select Channel, then Show key. Read the hex lines from top to bottom and
  share them through a secure channel. Never publish a private key.
- Join private asks for a local channel name and the existing hex or Base64 key.
- Join #channel strips leading hashes, removes whitespace and lowercases ASCII.
  The first 16 bytes of SHA-256 of the resulting name, including #, form the key.
  Anyone who knows the name can derive the key.
- Join Public uses the reference firmware's predefined MeshCore Public key.
- Existing names beginning with # can use Derive # key in Channel settings.
  This replaces the saved key for that channel.

Meshtastic channel keys remain explicit. Use the exact channel name and key
from the peer, or select Public key for its default PSK. The Rev 6 limitations
still apply. A TX-done indication does not confirm peer delivery.
