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
    if (json.empty() || json.size() > maxJson || !store.begin("wled-dial") ||
        store.putBytes("room", json.data(), json.size()) != json.size()) return false;
    // Retire old credentials only after the new blob was committed.
    if (store.isKey("config")) store.remove("config");
    return true;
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
    if (store.isKey("room")) {
        const size_t n = store.getBytesLength("room");
        if (!n || n > maxJson) return;
        std::string json(n, '\0');
        if (store.getBytes("room", &json[0], n) == n) decode(json, defaults(), active);
        return;
    }
    if (store.isKey("config")) {
        const String json = store.getString("config", "");
        store.end();
        if (decode(json.c_str(), defaults(), active))
            Serial.println(save(active) ? "Settings: migrated v0.6" : "Settings: migration not saved");
        return; // corrupt record or factory defaults must not reimport secrets
    }
    store.end();
    Settings seed = defaults();
    if (dial_config::populated) {
        seed.ssid = dial_config::wifi_ssid;
        seed.password = dial_config::wifi_password;
        seed.pages.emplace_back(1, dial_config::wled_host);
    }
    if (decode(encode(seed, true), Settings{}, active)) save(active);
#endif
}
}
