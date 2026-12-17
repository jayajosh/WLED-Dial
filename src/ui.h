#pragma once

#include "dial.h"

namespace ui {
void colourCheck();
void notice(const char *text);
void update(const dial::Dial &dial, const char *deviceName = "");
}
