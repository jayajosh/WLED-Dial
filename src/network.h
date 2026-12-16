#pragma once

#include "dial.h"

namespace network {
bool configured();
bool begin();
const char *deviceName();
void service(dial::Dial &dial, uint32_t now);
}
