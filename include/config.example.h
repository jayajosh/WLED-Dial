#pragma once

// Copy to include/config.local.h and edit only the local copy.
// Optional first-boot seed. Empty fields use web setup. Use a bare IPv4 address for WLED.
namespace dial_config {
constexpr char wifi_ssid[] = "";
constexpr char wifi_password[] = "";
constexpr char wled_host[] = "";
}  // namespace dial_config
