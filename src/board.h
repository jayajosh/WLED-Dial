#pragma once

#include "dial.h"

namespace board {
bool begin();
void showRing(dial::Rgb colour);
void startInputs();
bool bootHeld();
bool showAddress(uint32_t now);
bool asleep(uint32_t now, bool keepAwake);
void poll(dial::Dial &dial, uint32_t now);
}
