#include "config.h"
#include "settings.h"
#include <Preferences.h>
#include <esp_system.h>

namespace config {
Settings active;
char hostname[16], defaultAP[24];

Settings defaults() {
    Settings s;
    s.apSsid = defaultAP;
    return s;
}

bool save(const Settings &settings) {
    const auto json = encode(settings, true);
    Preferences store;
    // A single NVS value keeps an interrupted save from mixing revisions.
    return !json.empty() && json.size() <= maxJson && store.begin("wled-dial") &&
           store.putString("config", json.c_str()) == json.size();
}

void load() {
#ifndef DIAL_OFFLINE
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(hostname, sizeof(hostname), "dial-%02x%02x%02x", mac[3], mac[4], mac[5]);
    snprintf(defaultAP, sizeof(defaultAP), "WLED-Dial-%02X%02X%02X", mac[3], mac[4], mac[5]);
    active = defaults();
    Preferences store;
    if (!store.begin("wled-dial")) return;
    if (store.isKey("config")) {
        const String json = store.getString("config", "");
        decode(json.c_str(), defaults(), active);
        return; // corrupt record or factory defaults must not reimport secrets
    }
    store.end();
    Settings seed = defaults();
    if (dial_config::populated) {
        seed.ssid = dial_config::wifi_ssid;
        seed.password = dial_config::wifi_password;
        seed.host = dial_config::wled_host;
    }
    if (decode(encode(seed, true), Settings{}, active)) save(active);
#endif
}
}
