# Controller bench prototype

This is the first Faraday Mesh engineering slice. It implements a portable
profile-switch controller and signal classification with host tests. The
T-Deck target is a serial-only simulation. It does not initialize the SX1262,
display, touch controller or either mesh protocol. It cannot send messages.

The custom T-Deck board definition comes from Scooby Deck. See
[`boards/README.md`](boards/README.md) and the included GPL license text.

## Host tests

From this directory, with a C++17 compiler installed, run

    mkdir -p .build
    c++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/Controller.cpp test/test_controller.cpp -o .build/test_controller
    .build/test_controller

## T-Deck serial bench

Install PlatformIO Core, then run

    pio run -e tdeck
    pio device list
    pio run -e tdeck -t upload
    pio device monitor -b 115200

Use m or t to request a profile. Use p to simulate a pending message before
switching. Use w to wait, a to acknowledge, x to time out, n to switch now
or c to cancel. A timeout keeps the original profile active. This harness
uses volatile state and resets on reboot. It contains no real credentials.

## Integration contract

Implement RadioAdapter with the selected protocol stacks and a single radio
owner. Implement ProfileStore using versioned, validated persistence. The
adapter must validate hardware and regional limits before enabling TX.
On an immediate switch, cancel retries and mark the message unconfirmed
before calling switchNow(). An active transmission must finish or be safely
aborted by stop().

StartFailed means the old radio profile was restored. RestoreFailed latches
a radio fault and requires recovery. SaveFailed means the new radio profile
is running but its selection was not saved. Show that distinction to users.

Signal limits in the tests are illustrative. Set limits per validated modem
profile. A missing, expired or other-profile sample is stale. The eventual
display should use green, yellow, dark red on light red, and gray respectively.
