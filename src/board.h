#pragma once

#include "dial.h"

namespace board {
bool begin();
void showRing(dial::Rgb colour);
void startInputs();
void poll(dial::Dial &dial, uint32_t now);
}
