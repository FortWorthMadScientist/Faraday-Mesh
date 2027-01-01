# Rev 12

## Bluetooth and radio selection

Bluetooth remains enabled for advertising while the phone is disconnected.
A paired, subscribed companion session reserves MeshCore. Unsubscribing or
disconnecting releases the radio and resumes the configured scan. Selecting
Meshtastic pauses advertising until returning to the dashboard or MeshCore.
If Bluetooth reconnects while scanning, MeshCore takes ownership after any
current transmission completes.

## Chat history

The history writer accepts UTF-8 messages and normalizes line breaks for the
small screen. The screen uses '?' for characters outside its font. Existing
Rev 11 history is read using the old format and migrated on the next save.
The last four messages per room are saved. If NVS cannot write, recent chats
remain available in a four-room RAM cache until restart or eviction. The
screen reports the NVS failure and USB serial logs the reason category.
No settings or histories are erased automatically.

## Screen and keyboard

GPS label and coordinates share a compact row. The dashboard no longer
prints a status line between GPS and the buttons. Screen timeout turns off the
keyboard backlight; touch or a key wakes both. A failed keyboard I2C write is
retried.

## Test on the device

1. Pair the MeshCore app and send a channel message. Check local history,
   peer reception and the phone's channel view separately.
2. Disconnect in the app. Tap Meshtastic and verify it opens. Return home
   and reconnect to MeshCore.
3. Wait for screen timeout and check the keyboard goes dark. Wake with touch
   or a key and check the backlight returns.
4. Verify GPS coordinates and the compact card layout outdoors.

Hardware and stock-app interoperability still require testing. If history
reports an NVS failure, capture the USB serial output at 115200 baud.
