#include "network.h"

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <memory>
#include <esp_http_client.h>
#include <esp_netif.h>
#include <esp_wifi.h>

#include "config.h"
#include "web.h"
#include <ESPmDNS.h>
#include "wled.h"

namespace network {
namespace {

struct Job {
    dial::Request request;
    uint32_t generation;
};

struct Reply {
    dial::Light state;
    wled::DeviceName name;
    dial::Kind kind;
    uint32_t generation;
    bool success;
    dial::Presets *presets;
};

QueueHandle_t jobs, replies;
wled::DeviceName displayedName;
std::atomic<uint32_t> disconnects{0};
constexpr int maxBody = 32768;
constexpr int maxList = 2 * 1024 * 1024;
char *body;
int capacity;
// These snapshots belong exclusively to the HTTP worker. No JSON crosses
// the UI queue and nothing is saved on the controller to implement undo.
std::string latest, beforePreset, restore;

bool isRead(dial::Kind kind) {
    return kind == dial::Kind::Read || kind == dial::Kind::Info || kind == dial::Kind::List;
}

bool exchange(esp_http_client_handle_t client, const dial::Request &request, Reply &result) {
    const bool get = isRead(request.kind);
    const bool list = request.kind == dial::Kind::List;
    const int limit = list ? capacity : maxBody;
    char json[128];
    const bool undo = request.kind == dial::Kind::Restore;
    const int size = get ? 0 : undo ? restore.size() : wled::patch(request, json, sizeof(json));
    if (!get && (!size || esp_http_client_set_header(client, "Content-Type", "application/json") != ESP_OK))
        return false;
    const uint32_t started = millis();
    if (esp_http_client_open(client, size) != ESP_OK) return false;
    if (size && esp_http_client_write(client, undo ? restore.c_str() : json, size) != size) return false;
    const int length = esp_http_client_fetch_headers(client);
    if (length < 0 || length > limit || esp_http_client_get_status_code(client) != 200)
        return false;

    int used = 0;
    do {
        if (millis() - started >= (list ? 15000U : 3000U) || used == limit) return false;
        const int chunk = min(1024, limit - used);
        const int n = esp_http_client_read(client, body + used, chunk);
        if (n < 0 || (!n && !esp_http_client_is_complete_data_received(client))) return false;
        used += n;
    } while (length ? used < length : !esp_http_client_is_complete_data_received(client));
    if (length && used != length) return false;
    if (list) return wled::parsePresets(body, used, *result.presets);
    if (request.kind == dial::Kind::Info) return wled::parseName(body, used, result.name);
    if (get) {
        if (!wled::parseState(body, used, result.state, &latest)) return false;
        if (!beforePreset.empty()) {
            restore = wled::restorePatch(beforePreset, latest);
            beforePreset.clear();
        }
        return true;
    }
    if (!wled::acknowledged(body, used)) return false;
    if (request.kind == dial::Kind::Preset) {
        beforePreset = latest;
        restore.clear();
    }
    return true;
}

bool perform(const dial::Request &request, Reply &result) {
    esp_http_client_config_t cfg = {};
    cfg.host = config::active.host.c_str();
    cfg.port = 80;
    cfg.path = request.kind == dial::Kind::Info ? "/json/info" :
               request.kind == dial::Kind::List ? "/presets.json" : "/json/state";
    cfg.transport_type = HTTP_TRANSPORT_OVER_TCP;
    cfg.method = isRead(request.kind) ? HTTP_METHOD_GET : HTTP_METHOD_POST;
    cfg.timeout_ms = 1100;
    cfg.disable_auto_redirect = true;
    auto client = esp_http_client_init(&cfg);
    if (!client) return false;
    const bool ok = exchange(client, request, result);
    if (!ok) {
        Serial.printf("WLED %s failed: HTTP %d\n",
                      request.kind == dial::Kind::Info ? "info" :
                      request.kind == dial::Kind::List ? "presets" : "state",
                      esp_http_client_get_status_code(client));
    }
    esp_http_client_cleanup(client);
    return ok;
}

// An associated station can stay in WL_IDLE_STATUS indefinitely without a
// lease. Retry DHCP on that interface first, without dropping the radio link.
void retryDhcp() {
    auto *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip{};
    if (!sta || esp_netif_get_ip_info(sta, &ip) != ESP_OK || ip.ip.addr != 0) return;
    esp_netif_dhcp_status_t status;
    if (esp_netif_dhcpc_get_status(sta, &status) != ESP_OK) return;
    if (status == ESP_NETIF_DHCP_STARTED && esp_netif_dhcpc_stop(sta) != ESP_OK) return;
    const esp_err_t result = esp_netif_dhcpc_start(sta);
    Serial.printf("Wi-Fi: DHCP retry result=%d RSSI=%d\n", int(result), int(WiFi.RSSI()));
}

std::atomic<bool> usingDhcp{true};

void startStation(const config::WifiProfile &profile) {
    WiFi.mode(web::inSetup() ? WIFI_AP_STA : WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    WiFi.setMinSecurity(profile.password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK);
    IPAddress ip, gateway, mask;
    usingDhcp = profile.dhcp();
    if (!profile.dhcp()) {
        ip.fromString(profile.ip.c_str());
        gateway.fromString(profile.gateway.c_str());
        mask.fromString(profile.mask.c_str());
    }
    // A zero local address explicitly re-enables DHCP after a static profile.
    if (!WiFi.config(ip, gateway, mask, gateway)) return;
    WiFi.setAutoReconnect(true);
    uint8_t bssid[6];
    WiFi.begin(profile.ssid.c_str(), profile.password.c_str(), 0,
               config::parseBssid(profile.bssid, bssid) ? bssid : nullptr);
}

void worker(void *) {
    WiFi.persistent(false);
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
        ++disconnects;
        Serial.printf("Wi-Fi disconnected: reason %u\n", info.wifi_sta_disconnected.reason);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.onEvent([](WiFiEvent_t) { Serial.println(usingDhcp ? "Wi-Fi: DHCP ready" : "Wi-Fi: static IP ready"); },
                 ARDUINO_EVENT_WIFI_STA_GOT_IP);
    WiFi.onEvent([](WiFiEvent_t) { Serial.println("Wi-Fi: associated"); },
                 ARDUINO_EVENT_WIFI_STA_CONNECTED);
    WiFi.onEvent([](WiFiEvent_t) { ++disconnects; }, ARDUINO_EVENT_WIFI_STA_LOST_IP);
    const auto &s = config::active;
    size_t index = 0;
    startStation(s);
    if (s.apMode == config::Always) web::hotspot();
    uint32_t lastAttempt = millis();
    uint32_t lastOnline = lastAttempt;
    uint32_t lastAddress = lastAttempt;
    bool advertised = false;
    bool connectedOnce = false, temporaryExpired = false;
    uint32_t opened = 0;
    uint32_t associationStart = lastAttempt;
    bool retriedDhcp = false;
    uint32_t lastInfo = 0;
    uint32_t infoGeneration = 0;
    bool needInfo = true;
    for (;;) {
        const auto status = WiFi.status();
        const uint32_t now = millis();
        if (status == WL_CONNECTED) {
            connectedOnce = true;
            lastAddress = lastOnline = now;
            if (s.apMode != config::Always && web::inSetup() && !WiFi.softAPgetStationNum())
                web::stopHotspot();
            if (!advertised && (advertised = MDNS.begin(config::hostname)))
                MDNS.addService("http", "tcp", 80);
        } else if (now - lastAddress >= 60000 && !web::inSetup() &&
                   (s.apMode == config::Disconnected || s.apMode == config::Always ||
                    (!connectedOnce && !temporaryExpired))) {
            if (web::hotspot()) opened = now;
            lastAddress = now;
        }
        if (s.apMode == config::Temporary && web::inSetup() &&
            now - opened >= 300000 && !WiFi.softAPgetStationNum()) {
            web::stopHotspot();
            temporaryExpired = true;
        }
        // Bound total time offline even if association keeps flapping.
        // Reset only the station, never the UI or stored settings.
        const bool canRestart = !web::inSetup() || (!s.extra.empty() && !WiFi.softAPgetStationNum());
        if (canRestart && now - lastOnline >= (s.extra.empty() ? 30000U : 15000U) && !WiFi.isConnected()) {
            Serial.println("Wi-Fi: restarting station");
            ++disconnects;
            if (advertised) MDNS.end();
            advertised = false;
            if (web::inSetup()) WiFi.disconnect(false, false);
            else WiFi.mode(WIFI_OFF);
            vTaskDelay(pdMS_TO_TICKS(300));
            index = (index + 1) % (s.extra.size() + 1);
            if (index) startStation(s.extra[index - 1]);
            else startStation(s);
            lastOnline = associationStart = lastAttempt = millis();
            retriedDhcp = false;
            continue;
        }
        if (status == WL_IDLE_STATUS) {
            if (usingDhcp && !retriedDhcp && now - associationStart >= 10000) {
                retryDhcp();
                retriedDhcp = true;
            }
        } else {
            associationStart = now;
            retriedDhcp = false;
            if (status != WL_CONNECTED && now - lastAttempt >= 10000) {
                lastAttempt = now;
                esp_wifi_connect();
            }
        }
        Job job;
        if (xQueueReceive(jobs, &job, pdMS_TO_TICKS(250)) != pdTRUE) continue;
        Reply reply{};
        reply.kind = job.request.kind;
        reply.generation = job.generation;
        auto connected = [&] { return WiFi.isConnected() && job.generation == disconnects.load(); };
        reply.success = connected();
        if (reply.success && job.request.kind == dial::Kind::Preset) {
            // Another client may have changed the light since the idle poll.
            dial::Request read;
            read.kind = dial::Kind::Read;
            reply.success = perform(read, reply) && connected();
        }
        if (reply.success) reply.success = perform(job.request, reply);
        xQueueSend(replies, &reply, portMAX_DELAY);
        // Publish state first. Optional metadata must never fail a state read,
        // acknowledge a pending edit, or trigger a write.
        if (!reply.success || job.generation != disconnects.load()) {
            needInfo = true;
        } else if (job.request.kind == dial::Kind::Read &&
                   (needInfo || infoGeneration != job.generation || millis() - lastInfo >= 60000)) {
            needInfo = false;
            infoGeneration = job.generation;
            lastInfo = millis();
            dial::Request info;
            info.kind = dial::Kind::Info;
            reply.kind = info.kind;
            if (perform(info, reply)) xQueueSend(replies, &reply, portMAX_DELAY);
            if (job.generation != disconnects.load()) continue;
            info.kind = reply.kind = dial::Kind::List;
            reply.presets = new (std::nothrow) dial::Presets;
            reply.success = reply.presets && perform(info, reply);
            xQueueSend(replies, &reply, portMAX_DELAY);
        }
    }
}

}  // namespace

const char *deviceName() { return displayedName.text; }

bool configured() {
    return !config::active.ssid.empty() && !config::active.host.empty();
}

bool begin() {
    if (config::active.ssid.empty()) return false;
    body = static_cast<char *>(ps_malloc(maxList));
    capacity = body ? maxList : maxBody;
    if (!body) body = static_cast<char *>(malloc(maxBody));
    jobs = xQueueCreate(1, sizeof(Job));
    replies = xQueueCreate(1, sizeof(Reply));
    return body && jobs && replies &&
           xTaskCreatePinnedToCore(worker, "WLED", 10240, nullptr, 1, nullptr, 0) == pdPASS;
}

void service(dial::Dial &dial, uint32_t now) {
    // Invalidate even a short Wi-Fi outage between two UI iterations. Neither
    // a queued write nor a late reply may cross this connection boundary.
    static uint32_t generation = 0;
    const uint32_t current = disconnects.load();
    if (current != generation) {
        generation = current;
        dial.disconnected();
    }
    Reply reply;
    if (xQueueReceive(replies, &reply, 0) == pdTRUE) {
        std::unique_ptr<dial::Presets> list(reply.presets);
        if (reply.generation != generation) return;
        if (reply.kind == dial::Kind::List) {
            if (reply.success) {
                Serial.printf("WLED: %u presets received\n", unsigned(list->size()));
                dial.setPresets(std::move(*list));
            } else dial.listFailed();
        } else if (reply.kind == dial::Kind::Info) {
            if (!displayedName.text[0]) Serial.println("WLED: device name received");
            displayedName = reply.name;
        } else {
            dial.finish(now, reply.success, reply.state);
        }
    }
    if (!WiFi.isConnected()) {
        if (dial.link() == dial::Link::Ready) dial.disconnected();
        return;
    }
    const Job job{dial.next(now), generation};
    if (job.request.kind != dial::Kind::Idle && xQueueSend(jobs, &job, 0) != pdTRUE)
        dial.finish(now, false, {});
}

}  // namespace network
