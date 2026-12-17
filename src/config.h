#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace config {
struct Shortcut {
    std::string host, name;
};

struct WifiProfile {
    std::string ssid, password, bssid;
    std::string ip = "0.0.0.0", gateway = "0.0.0.0", mask = "255.255.255.0";
    bool dhcp() const { return ip == "0.0.0.0"; }
};

enum ApMode { AtBoot, Disconnected, Always, Never, Temporary };

struct Settings : WifiProfile {
    std::vector<WifiProfile> extra;
    std::string apSsid = "WLED-Dial-Setup", apPassword;
    bool apHidden = false;
    int apChannel = 1, apMode = AtBoot;
    std::string host, name;
    std::vector<Shortcut> links; // browser only; never WLED write targets
    int display = 50, ring = 50, timeout = 0;
    int brightnessStep = 12, hueStep = 5, presetDelay = 450;
    bool reverse = false;
};

// Only load() changes the active settings, before either worker starts.
extern Settings active;
extern char hostname[16], defaultAP[24];
Settings defaults();
void load();
bool save(const Settings &settings);
std::string encode(const Settings &settings, bool privateStorage = false);
bool decode(const std::string &json, const Settings &previous, Settings &result);
bool validHost(const std::string &host);
bool parseBssid(const std::string &s, uint8_t *out);
constexpr size_t maxJson = 3584;
}
