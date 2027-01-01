# Forge Mesh Web Flasher
Static HTTPS installer. Serve the contents of dist/ from a secure origin (GitHub Pages or a Site). The web UI uses ESP Web Tools v10 and Web Serial; no device traffic is sent to a server. The library is loaded from unpkg on supported browsers.
## Rev 17 artifacts
Application: exact user-tested Forge_Mesh_Native_Splash_Rev17.bin; bootloader/partition table from the same PlatformIO build; boot_app0.bin from espressif/arduino-esp32 tag 2.0.17, Git blob 13562cabb9648287fdf70d2a22789fdf1e4156b4. App and bootloader images are ESP32-S3, DIO, 16 MB, 80 MHz, and their embedded SHA-256 digests verify. The merged binary preserves their headers and fills gaps with erased 0xff bytes.
Offsets: bootloader 0x0000, partition table 0x8000, OTA initialization 0xe000, app 0x10000.
**Clean standalone install erases internal flash.** It is not a Launcher upgrade; the separate application image is provided for Launcher. Physical testing of the complete USB install remains necessary.
For future releases add a firmware/version directory with manifest and verified artifacts, update release.json, the release metadata and download paths in index.html, and validate all referenced assets. This catalog deliberately does not flash dynamically discovered or unvalidated release assets.
