# Rev 16 buffered display

The dashboard, lists, settings, chat and text fields now render into a
320 x 240 RGB565 framebuffer. Completed regions are sent to the LCD after
rendering. When PSRAM is available, a shadow buffer identifies unchanged
pixels so repeated status updates can skip unnecessary LCD transfers.

The SPI transfer buffer is aligned for the ESP32 Arduino SPI implementation.
The "Tap for chats" dashboard labels are white. Splash playback is unchanged.

The framebuffer uses 153,600 bytes. An optional shadow buffer uses another
153,600 bytes. The firmware prefers PSRAM. If framebuffer allocation fails,
the firmware logs a warning and uses direct drawing. If only shadow allocation
fails, buffered drawing continues without pixel comparison.

Host tests cover rectangle comparison and copying. Physical verification
should include dashboard signal updates, navigation, scrolling settings,
typing, GPS status and Bluetooth chat.
