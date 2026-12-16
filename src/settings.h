#pragma once

#if __has_include("config.local.h")
#include "config.local.h"
#else
#include "config.example.h"
#endif

namespace dial_config {
constexpr bool populated = wifi_ssid[0] && wifi_password[0] && wled_host[0];
}
