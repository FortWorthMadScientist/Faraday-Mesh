# Rev 11 GPS

The T-Deck Plus UART is ESP32 RX GPIO44 and TX GPIO43. Rev 10 had the
arguments reversed. Rev 11 uses the corrected mapping and probes 38400 and
9600 baud until it receives checksum-valid NMEA. A valid stream locks the
baud even without a position fix. After 20 seconds without valid sentences,
auto mode resumes probing.

Tap the GPS card on the dashboard to open receiver status. It shows baud,
received bytes, valid sentence count, last sentence, fix quality and satellite
counts when supplied by the receiver. Auto, 9600 and 38400 select the baud
mode and save it in NVS. Retry restarts the UART.

GGA and RMC supply position; RMC can synchronize the clock once a valid
dated fix is available. GPS location sharing remains controlled separately
in MeshCore settings. Position is not fabricated when there is no fix.

## Outdoor test

1. Use the T-Deck Plus with its GPS module installed. The base T-Deck can
   require an external GNSS module.
2. Select Auto, go outdoors with a clear view of the sky, and allow several
   minutes for a cold start. Check the GPS card and status screen.
3. Valid NMEA with no fix means the UART is working. If there are bytes but
   no valid NMEA, try 9600 and 38400 individually. No bytes at either speed
   suggests a power, wiring or module issue. Check whether another firmware
   gets a fix on the same unit.
4. Once fixed, confirm coordinates and satellite counts, then check clock
   synchronization. Hardware verification is still required.

References
- https://github.com/Xinyuan-LilyGO/T-Deck/blob/master/examples/GPSShield/GPSShield.ino
- https://wiki.lilygo.cc/products/t-deck-series/t-deck-plus/
