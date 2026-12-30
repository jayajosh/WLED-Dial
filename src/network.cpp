#include "network.h"

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <memory>
#include <esp_http_client.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <http_parser.h>
#include <lwip/netdb.h>

#include "config.h"
#include "library.h"
#include "web.h"
#include <ESPmDNS.h>
#include "wled.h"

namespace network {
namespace {

struct Work {
    dial::Job job;
    uint32_t generation;
};

struct Reply {
    uint32_t latency;
    dial::Light state;
    wled::DeviceName name;
    Work work;
    uint32_t address;
    bool success;
    dial::Presets *presets;
    lighting::Data *data;
};

QueueHandle_t jobs, replies;
int workers = 1;
portMUX_TYPE statusLock = portMUX_INITIALIZER_UNLOCKED;
Status published[config::maxDevices];
std::atomic<uint32_t> disconnects{0};
constexpr int maxBody = 32768;
constexpr int maxList = 2 * 1024 * 1024;

// Only one worker at a time can have a job for a given controller.
struct Snapshot {
    std::string before, restore;
    std::string expected;
    uint32_t generation=0;
    uint32_t address = 0;
};
Snapshot snapshots[config::maxDevices];

uint32_t resolve(const std::string &host) {
    IPAddress ip;
    if (config::validHost(host)) ip.fromString(host.c_str());
    else if (host.size() > 6 && host.compare(host.size() - 6, 6, ".local") == 0) {
        ip = MDNS.queryHost(host.substr(0, host.size() - 6).c_str(), 1200);
    } else {
        addrinfo hints{}, *answer = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &answer) || !answer) return 0;
        ip = reinterpret_cast<sockaddr_in *>(answer->ai_addr)->sin_addr.s_addr;
        freeaddrinfo(answer);
    }
    if (!ip[0] || ip[0] == 127 || ip[0] >= 224 || ip == WiFi.localIP() ||
        (web::inSetup() && ip == WiFi.softAPIP())) return 0;
    return uint32_t(ip);
}

bool isRead(dial::Kind kind) {
    return kind == dial::Kind::Read || kind == dial::Kind::Info || kind == dial::Kind::List ||
           kind == dial::Kind::Metadata;
}

// The pinned ESP HTTP client writes headers and JSON separately. A small
// second write can wait for a delayed TCP ACK, independently on each light.
// Send small state edits in one write, then use IDF's HTTP response parser.
bool sendEdit(const dial::Request &request, Reply &result) {
    char json[128], packet[512];
    const int size = wled::patch(request, json, sizeof(json));
    if (!size) return false;
    const IPAddress address(result.address);
    const int length = snprintf(packet, sizeof(packet),
        "POST /json/state HTTP/1.1\r\nHost: %s\r\nContent-Type: application/json\r\n"
        "Connection: close\r\nContent-Length: %d\r\n\r\n%s", address.toString().c_str(), size, json);
    if (length <= 0 || length >= int(sizeof(packet))) return false;

    const size_t limit = request.immediate ? maxBody : 512; // full state or short acknowledgement
    std::unique_ptr<char, decltype(&free)> buffer(static_cast<char *>(ps_malloc(limit)), free);
    if (!buffer) buffer.reset(static_cast<char *>(malloc(limit)));
    if (!buffer) return false;
    WiFiClient client;
    const uint32_t started = millis();
    auto current = [&] { return WiFi.isConnected() && result.work.generation == disconnects.load(); };
    // A busy controller may reject the connection immediately. In that
    // case no bytes have been sent, so it is safe to open one fresh socket.
    if (!client.connect(address, 80, 1100)) {
        if (millis() - started >= 80 || !current() || !client.connect(address, 80, 1100)) return false;
    }
    if (!current() || send(client.fd(), packet, length, 0) != length) return false;

    struct Response {
        char *body;
        size_t used, limit;
        bool complete;
    } response{buffer.get(), 0, limit, false};
    http_parser parser{};
    http_parser_init(&parser, HTTP_RESPONSE);
    parser.data = &response;
    http_parser_settings callbacks{};
    callbacks.on_body = [](http_parser *p, const char *data, size_t n) {
        auto &r = *static_cast<Response *>(p->data);
        if (p->status_code != 200 || r.complete || n > r.limit - r.used) return -1;
        memcpy(r.body + r.used, data, n);
        r.used += n;
        return 0;
    };
    callbacks.on_message_complete = [](http_parser *p) {
        static_cast<Response *>(p->data)->complete = true;
        return 0;
    };
    while (!response.complete) {
        if (millis() - started >= 2000) return false;
        const int n = recv(client.fd(), packet, sizeof(packet), 0);
        if (n < 0 || http_parser_execute(&parser, &callbacks, packet, n) != size_t(n) ||
            HTTP_PARSER_ERRNO(&parser) != HPE_OK || (!n && !response.complete)) return false;
    }
    return parser.status_code == 200 &&
           ((request.immediate && wled::parseState(response.body, response.used, result.state)) ||
            wled::acknowledged(response.body, response.used));
}

int readBody(esp_http_client_handle_t client, char *body, int limit, uint32_t started, bool list) {
    const int length = esp_http_client_fetch_headers(client);
    if (length < 0 || length > limit || esp_http_client_get_status_code(client) != 200)
        return 0;

    int used = 0;
    do {
        if (millis() - started >= (list ? 15000U : 3000U) || used == limit) return 0;
        const int chunk = min(1024, limit - used);
        const int n = esp_http_client_read(client, body + used, chunk);
        if (n < 0 || (!n && !esp_http_client_is_complete_data_received(client))) return 0;
        used += n;
    } while (length ? used < length : !esp_http_client_is_complete_data_received(client));
    return length && used != length ? 0 : used;
}

esp_http_client_handle_t openClient(const String &address, const char *path, bool get) {
    esp_http_client_config_t cfg = {};
    cfg.host = address.c_str();
    cfg.port = 80;
    cfg.path = path;
    cfg.transport_type = HTTP_TRANSPORT_OVER_TCP;
    cfg.method = get ? HTTP_METHOD_GET : HTTP_METHOD_POST;
    cfg.timeout_ms = 1100;
    cfg.disable_auto_redirect = true;
    return esp_http_client_init(&cfg);
}

bool metadata(const String &address, const char *path, JsonDocument &doc) {
    constexpr int limit = 64 * 1024;
    std::unique_ptr<char, decltype(&free)> buffer(static_cast<char *>(ps_malloc(limit)), free);
    if (!buffer) return false;
    auto client = openClient(address, path, true);
    if (!client) return false;
    const uint32_t started = millis();
    const int used = esp_http_client_open(client, 0) == ESP_OK ?
                     readBody(client, buffer.get(), limit, started, false) : 0;
    esp_http_client_cleanup(client);
    // Copy JSON strings into PSRAM before releasing the HTTP buffer.
    return used && !deserializeJson(doc, static_cast<const char *>(buffer.get()), used);
}

bool prepareLocal(const String &address, const dial::Job &job, Snapshot &history, std::string &post) {
    const auto catalog = library::current();
    if (!*job.choice.key && (!catalog || catalog->revision() != job.revision)) return false;
    auto live = library::document();
    if (!metadata(address, "/json", live)) {
        delay(100);
        if (!WiFi.isConnected() || !metadata(address, "/json", live)) return false;
    }
    for (const char *key : {"effects", "palettes"}) {
        if (live[key].is<JsonArray>()) continue;
        auto extra = library::document();
        if (metadata(address, !strcmp(key, "effects") ? "/json/effects" : "/json/palettes", extra))
            live[key].set(extra);
    }
    if (live.overflowed()) return false;
    if (*job.choice.key) {
        if (job.choice.customPage>=0) {
            auto page=library::document();
            const String path=String("/json/palx?page=")+job.choice.customPage;
            if (!metadata(address,path.c_str(),page) || !live["custom"].set(page["p"])) return false;
        }
        history.before.clear();
        if (!lighting::edit(job.choice,live.as<JsonObjectConst>(),post,history.restore)) return false;
        history.expected=post;
        return true;
    }
    post = catalog->patch(job.request.value.preset, live.as<JsonObjectConst>(),job.id);
    if (post.empty()) return false;
    // Take the undo snapshot from the same response used to map segments.
    std::string state;
    dial::Light before;
    if (serializeJson(live["state"], state) != measureJson(live["state"]) ||
        !wled::parseState(state.data(), state.size(), before, &history.before)) return false;
    history.restore.clear();
    return true;
}

bool exchange(esp_http_client_handle_t client, const dial::Request &request, Reply &result,
              Snapshot *history, bool capture, const std::string &local, bool &openFailed) {
    const bool get = isRead(request.kind);
    const bool list = request.kind == dial::Kind::List;
    int limit = list ? maxList : get ? maxBody : 512; // WLED acknowledgements only
    std::unique_ptr<char, decltype(&free)> buffer(static_cast<char *>(ps_malloc(limit)), free);
    if (!buffer) {
        if (list) limit = maxBody;
        buffer.reset(static_cast<char *>(malloc(limit)));
    }
    char *body = buffer.get();
    if (!body) return false;
    char json[128];
    if (!get && !history) return false;
    const std::string *payload = request.kind == dial::Kind::Restore ? &history->restore :
                                 request.kind == dial::Kind::LocalPreset ? &local : nullptr;
    const int size = get ? 0 : payload ? payload->size() : wled::patch(request, json, sizeof(json));
    if (!get && (!size || esp_http_client_set_header(client, "Content-Type", "application/json") != ESP_OK))
        return false;
    const uint32_t started = millis();
    if (esp_http_client_open(client, size) != ESP_OK) {
        openFailed = true;
        return false;
    }
    if (request.kind == dial::Kind::LocalPreset && !*result.work.job.choice.key) {
        auto catalog = library::current();
        if (!catalog || catalog->revision() != result.work.job.revision) return false;
    }
    if (size && (result.work.generation != disconnects.load() || !WiFi.isConnected() ||
        esp_http_client_write(client, payload ? payload->c_str() : json, size) != size)) return false;
    const int used = readBody(client, body, limit, started, list);
    if (!used) return false;
    if (list) return wled::parsePresets(body, used, *result.presets);
    if (request.kind == dial::Kind::Info) return wled::parseName(body, used, result.name);
    if (get) {
        if (result.data && deserializeJson(result.data->state,static_cast<const char *>(body),used))
            result.data->state.clear();
        std::string latest;
        const bool snapshot = history && (capture || !history->before.empty());
        if (!wled::parseState(body, used, result.state, snapshot ? &latest : nullptr)) return false;
        if (capture) {
            history->before = std::move(latest);
            history->restore.clear();
        } else if (snapshot) {
            history->restore = wled::restorePatch(history->before, latest);
            history->before.clear();
        }
        return true;
    }
    return wled::acknowledged(body, used);
}

bool perform(const dial::Request &request, Reply &result, Snapshot *history = nullptr,
             bool capture = false) {
    if (!result.address) return false;
    if (stateEdit(request.kind)) {
        const bool ok = sendEdit(request, result);
        if (!ok) Serial.println(request.immediate ? "WLED: master power unconfirmed" : "WLED: edit unconfirmed");
        return ok;
    }
    const String address = IPAddress(result.address).toString();
    const char *path = request.kind == dial::Kind::Info ? "/json/info" :
                       request.kind == dial::Kind::List ? "/presets.json" : "/json/state";
    std::string local;
    if (request.kind == dial::Kind::LocalPreset &&
        (!history || !prepareLocal(address, result.work.job, *history, local))) return false;
    const uint32_t started = millis();
    for (int attempt = 0; ; ++attempt) {
        auto client = openClient(address, path, isRead(request.kind));
        if (!client) return false;
        bool openFailed = false;
        const bool ok = exchange(client, request, result, history, capture, local, openFailed);
        const int status = esp_http_client_get_status_code(client);
        esp_http_client_cleanup(client);
        if (ok) return true;
        // Some controllers refuse the next socket immediately after /json.
        // Only open failures are safe: the preset body has never been sent.
        if (request.kind == dial::Kind::LocalPreset && openFailed && !attempt) {
            delay(100);
            if (WiFi.isConnected() && result.work.generation == disconnects.load()) continue;
        }
        // A short socket refusal is common just after a command. Only the
        // read-only state endpoint may retry after starting a request.
        if (!attempt && request.kind == dial::Kind::Read && !status &&
            millis() - started < 80 && WiFi.isConnected()) continue;
        Serial.printf("WLED %s failed: HTTP %d\n", request.kind == dial::Kind::Info ? "info" :
                      request.kind == dial::Kind::List ? "presets" : "state", status);
        return false;
    }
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

void serviceJob(TickType_t wait) {
    Reply reply{};
    if (xQueueReceive(jobs, &reply.work, wait) != pdTRUE) return;
    const auto &job = reply.work.job;
    const auto started=millis();
    auto &history = snapshots[job.id - 1];
    auto connected = [&] { return WiFi.isConnected() && reply.work.generation == disconnects.load(); };
    reply.address = job.address;
    // Resolve only for reads. Every edit uses the IP of the last accepted sample.
    if (connected() && !reply.address && job.request.kind == dial::Kind::Read)
        reply.address = resolve(job.host);
    if (history.address != reply.address || history.generation!=reply.work.generation) {
        history = Snapshot{};
        history.address = reply.address;
        history.generation=reply.work.generation;
    }
    reply.success = connected() && reply.address;
    if (reply.success && job.request.kind == dial::Kind::List) {
        reply.presets = new (std::nothrow) dial::Presets;
        reply.success = reply.presets != nullptr;
    }
    if (reply.success && job.request.kind == dial::Kind::Preset) {
        dial::Request read;
        read.kind = dial::Kind::Read;
        reply.success = perform(read, reply, &history, true) && connected();
    }
    if (reply.success && (job.request.kind==dial::Kind::Read || job.request.kind==dial::Kind::Metadata))
        reply.data=new (std::nothrow) lighting::Data;
    if (job.request.kind==dial::Kind::Metadata) {
        const char *paths[]={"/json/effects","/json/palettes","/json/fxdata"};
        String path=job.revision<3?String(paths[job.revision]):String("/json/palx?page=")+(job.revision-3);
        reply.success=reply.data && connected() && metadata(IPAddress(reply.address).toString(),path.c_str(),reply.data->state);
    } else if (reply.success) reply.success = perform(job.request, reply, &history);
    if (reply.success && job.request.kind==dial::Kind::Read && reply.data && !history.expected.empty()) {
        reply.data->mismatch=!lighting::matches(reply.data->state,history.expected);
        history.expected.clear();
    }
    // Keep preset undo while a failed state poll gets its read-only recheck.
    if (!reply.success && !isRead(job.request.kind)) history = Snapshot{};
    reply.latency=millis()-started;
    xQueueSend(replies, &reply, portMAX_DELAY);
}

void httpWorker(void *) {
    for (;;) serviceJob(portMAX_DELAY);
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
        serviceJob(pdMS_TO_TICKS(250));
    }
}

}  // namespace

Status status(int id) {
    if (id < 1 || id > config::maxDevices) return {};
    portENTER_CRITICAL(&statusLock);
    const Status copy = published[id - 1];
    portEXIT_CRITICAL(&statusLock);
    return copy;
}

// Called on HTTPD's task. No room state, undo history or edit queues are touched.
bool probe(const std::string &host, Status &result) {
    if (!WiFi.isConnected()) return false;
    Reply reply{};
    reply.address = resolve(host);
    dial::Request read;
    read.kind = dial::Kind::Read;
    if (!perform(read, reply)) return false;
    read.kind = dial::Kind::Info;
    if (perform(read, reply)) result.name = reply.name;
    result.address = reply.address;
    result.link = dial::Link::Ready;
    return true;
}

bool begin() {
    if (config::active.ssid.empty()) return false;
    int enabled = 0;
    for (const auto &p : config::active.pages) if (p.device() && p.enabled) ++enabled;
    const int capacity = config::multiple && enabled ? enabled : 1;
    jobs = xQueueCreate(capacity, sizeof(Work));
    replies = xQueueCreate(capacity, sizeof(Reply));
    if (!jobs || !replies ||
        xTaskCreatePinnedToCore(worker, "WLED", 10240, nullptr, 1, nullptr, 0) != pdPASS) return false;
    // Up to one in-flight edit per enabled controller. Keep headroom for
    // Wi-Fi, HTTPD and TCP buffers if the board is low on internal RAM.
    while (workers < capacity && ESP.getFreeHeap() >= 96 * 1024) {
        if (xTaskCreatePinnedToCore(httpWorker, "WLED-HTTP", 8192, nullptr, 1, nullptr, 0) != pdPASS) break;
        ++workers;
    }
    if (workers < capacity) Serial.printf("WLED: limited to %d parallel requests\n", workers);
    return true;
}

void service(dial::Room &room, uint32_t now) {
    // Invalidate even a short Wi-Fi outage between two UI iterations. Neither
    // a queued write nor a late reply may cross this connection boundary.
    static uint32_t generation = 0;
    static int outstanding = 0;
    static bool draining = false;
    const uint32_t current = disconnects.load();
    const bool connected = WiFi.isConnected();
    if (current != generation || (!connected && room.anyOnline())) {
        generation = current;
        room.disconnected();
        draining = outstanding > 0;
        portENTER_CRITICAL(&statusLock);
        for (auto &s : published) {
            s.address = 0;
            s.link = dial::Link::Stale;
            s.duplicate = false;
        }
        portEXIT_CRITICAL(&statusLock);
    }
    Reply reply;
    while (xQueueReceive(replies, &reply, 0) == pdTRUE) {
        --outstanding;
        std::unique_ptr<dial::Presets> list(reply.presets);
        std::unique_ptr<lighting::Data> data(reply.data);
        if (draining || reply.work.generation != generation) continue;
        const auto &job = reply.work.job;
        if (reply.success && list) Serial.printf("WLED: %u presets received\n", unsigned(list->size()));
        if (reply.success && job.request.kind == dial::Kind::Info)
            Serial.println("WLED: device name received");
        room.finish(job, now, reply.success, reply.address, reply.state, reply.name.text, list.get(),data.get());
        auto s=status(job.id);
        ++s.requests;
        if (!reply.success) ++s.failures;
        s.latency=reply.latency;
        if (reply.success && job.request.kind==dial::Kind::Info) s.name=reply.name;
        s.address = room.address(job.id);
        s.link = room.device(job.id).link();
        s.duplicate = room.duplicate(job.id);
        strlcpy(s.name.text, room.reportedName(job.id), sizeof(s.name.text));
        portENTER_CRITICAL(&statusLock);
        published[job.id - 1] = s;
        portEXIT_CRITICAL(&statusLock);
    }
    // Wait for workers to finish old sessions before reusing a snapshot.
    if (!outstanding) draining = false;
    if (!connected || draining) return;
    while (outstanding < workers) {
        // Leave the extra capacity free for user input. Dispatch all ready
        // group members this frame without waiting for earlier replies.
        const Work work{room.next(now, outstanding >= 2), generation};
        if (!work.job.id) break;
        if (xQueueSend(jobs, &work, 0) == pdTRUE) ++outstanding;
        else {
            room.finish(work.job, now, false, 0, {});
            break;
        }
    }
}

}  // namespace network
