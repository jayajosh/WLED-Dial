#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace config {
constexpr int maxDevices = 8, maxGroups = 8;
constexpr int defaultBrightnessStep = 5;  // percentage points per detent
#ifdef DIAL_SINGLE
constexpr bool multiple = false;
#else
constexpr bool multiple = true;
#endif
// ID 0 is All Lights. IDs 1..8 are controllers. The remaining IDs
// identify groups. Order is independent of ID, including after removal.
struct Page {
    int id;
    std::string host, name;
    bool enabled = true, all = true;
    bool hidden = false;
    unsigned members = 0;
    int16_t segments[maxDevices]={-1,-1,-1,-1,-1,-1,-1,-1};
    Page(int id = 0, const std::string &host = "", const std::string &name = "")
        : id(id), host(host), name(name) {}
    bool device() const { return id > 0 && id <= maxDevices; }
    unsigned deviceMask() const { return device() ? 1U << (id - 1) : 0; }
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
    std::vector<Page> pages{Page{}};
    int display = 50, ring = 50, timeout = 30;
    int wakePage = 0, wakeMode = 0; // stable page ID and dial::Mode
    int brightnessStep = defaultBrightnessStep, hueStep = 5, presetDelay = 450;
    bool reverse = false, wakeGroup = true;
    bool relative = false;
    std::string favourites, hiddenNames;
    int colourStep = 5;
    int dimAfter=0, pressAction=0, tapAction=1;
    std::string modeOrder="htpsefacg";
    bool accelerate=false, rememberPage=false, invertSwipe=false, advanced=true, startAtWake=false;
    int palettePage=0; // 0: Colour, 1: Palette
    std::string extraPages, palettePresets;
    bool hasPage(char code) const { return extraPages.find(code)!=std::string::npos; }
    bool needsPalettes() const { return palettePage || hasPage('x') || hasPage('q'); }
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
bool normalizeHost(std::string &host);
bool parseBssid(const std::string &s, uint8_t *out);
constexpr size_t maxJson = 8192;
}
