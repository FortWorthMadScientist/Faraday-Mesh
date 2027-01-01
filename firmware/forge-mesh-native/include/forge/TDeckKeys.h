#pragma once
namespace forge {
// Call from the same loop that owns the touch I2C bus.
void beginTDeckKeys();
int readTDeckKey();
void setTDeckKeyboardBacklight(unsigned char level);
void serviceTDeckKeyboardBacklight();
}
