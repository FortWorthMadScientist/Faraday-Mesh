# Rev 17 native splash

RevB artwork is compiled into the application as native RGB565. The renderer
illuminates masked mesh pixels with two moving amber pulses. It updates only
affected 16 x 16 tiles. The original JPEG/frame-pack playback and its decoder
have been removed. The PNG is an artwork reference only. No SD splash file is
required.

Playback starts after LCD initialization and runs cooperatively during startup.
The dashboard opens when startup is ready and 1.26 seconds have elapsed.
Touch or keyboard input skips playback. A retained boot marker skips the splash
after an interrupted boot when RTC memory survives the reset.

The supplied pulse routes are closed at their endpoints to avoid jumps when
they repeat. The display callback uses aligned, synchronous SPI transfers.
The existing buffered UI and radio code remain in place.

Host tests verify artwork bounds, mask-only changes, timing wraparound and
baseline rendering. Physical playback speed and appearance require a T-Deck test.
