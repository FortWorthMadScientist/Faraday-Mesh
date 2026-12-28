# Build status · Rev A controller bench

## Verified

- Host C++17 controller tests passed with warnings treated as errors.
- PlatformIO Core 6.2.0 built the `tdeck` target with espressif32 6.11.0.
- Arduino framework package 3.20017.241212+sha.dcc1105b.
- Build used 18,836 bytes of RAM and 268,489 bytes of program flash.
- Application image SHA-256 for this local build
  `df21f1283b17d247a9b06bbf0cf4607aa5b116753721a4f92365164feeeb1a4c`.

## Limits

The application is a serial-only simulation. It does not drive the radio or
screen and has not been flashed or tested on hardware. Build success verifies
compilation and linking only. The image is not a MeshCore or Meshtastic node.
The hash identifies this local build and may differ on another build host.

## Next integration

1. Select and validate the protocol foundation and its licenses.
2. Implement a single radio owner and real protocol adapters.
3. Add persistent profiles and a T-Deck display and input layer.
4. Test two-way traffic and switching against known-good peers.
