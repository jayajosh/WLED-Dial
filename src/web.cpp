#include "web.h"
#include "config.h"
#include "page.h"
#include "library.h"
#include "network.h"

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_wifi.h>
#include <ArduinoJson.h>
#include <atomic>
#include <algorithm>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <lwip/sockets.h>
#include "portal.h"

namespace web {
namespace {
std::atomic<bool> setup{false}, ready{false};
bool recovery = false;
char code[9];
constexpr char target[] = "WLED-DIAL:CROWPANEL-128:S3:16M:OTA1";
extern const char scriptStart[] asm("_binary_src_preset_import_js_start");
extern const char scriptEnd[] asm("_binary_src_preset_import_js_end");
extern const char controllersStart[] asm("_binary_src_controllers_js_start");
extern const char controllersEnd[] asm("_binary_src_controllers_js_end");

esp_err_t send(httpd_req_t *r, const char *status, const char *type, const char *data) {
    httpd_resp_set_status(r, status);
    httpd_resp_set_type(r, type);
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
    return httpd_resp_sendstr(r, data);
}

esp_err_t error(httpd_req_t *r, const char *message) {
    send(r, "400 Bad Request", "text/plain", message);
    return ESP_FAIL; // close rather than interpreting an unread body as a new request
}

bool header(httpd_req_t *r, const char *name, const char *expected) {
    char value[64];
    return httpd_req_get_hdr_value_str(r, name, value, sizeof(value)) == ESP_OK &&
           strcmp(value, expected) == 0;
}

bool localHost(httpd_req_t *r) {
    char value[64];
    if (httpd_req_get_hdr_value_str(r, "Host", value, sizeof(value)) != ESP_OK) return false;
    String host(value);
    host.toLowerCase();
    if (host.endsWith(":80")) host.remove(host.length() - 3);
    if (host.endsWith(".")) host.remove(host.length() - 1);
    return host == config::hostname || host == String(config::hostname) + ".local" ||
           (inSetup() && host == WiFi.softAPIP().toString()) ||
           (WiFi.isConnected() && host == WiFi.localIP().toString());
}

// Probe requests use the phone OS's own Host header. Redirect only HTTP
// arriving through the setup interface, never requests on the home LAN.
esp_err_t portalRedirect(httpd_req_t *r) {
    sockaddr_storage local{};
    socklen_t length = sizeof(local);
    uint32_t destination = 0;
    if (!getsockname(httpd_req_to_sockfd(r), reinterpret_cast<sockaddr *>(&local), &length)) {
        if (local.ss_family == AF_INET)
            destination = reinterpret_cast<sockaddr_in *>(&local)->sin_addr.s_addr;
        if (local.ss_family == AF_INET6) {
            const auto &addr = reinterpret_cast<sockaddr_in6 *>(&local)->sin6_addr;
            const uint8_t mapped[12] = {0,0,0,0,0,0,0,0,0,0,255,255};
            if (!memcmp(addr.s6_addr, mapped, 12)) memcpy(&destination, addr.s6_addr + 12, 4);
        }
    }
    if (r->method != HTTP_GET || !inSetup() || !destination || destination != uint32_t(WiFi.softAPIP()))
        return send(r, "404 Not Found", "text/plain", "Not found");
    const String url = "http://" + WiFi.softAPIP().toString() + "/#wifi";
    httpd_resp_set_hdr(r, "Location", url.c_str());
    return send(r, "302 Found", "text/plain", "Open dial setup");
}

esp_err_t networks(httpd_req_t *r) {
    // This runs on HTTPD's task, never the input/render task.
    const int count = WiFi.scanNetworks(false, false, false, 150);
    if (count < 0) return error(r, "Scan unavailable. Enter the network name manually.");
    JsonDocument list;
    JsonArray names = list.to<JsonArray>();
    for (int i = 0; i < count && names.size() < 32; ++i) {
        const String name = WiFi.SSID(i);
        if (!name.length()) continue;
        bool duplicate = false;
        for (JsonVariantConst entry : names) if (entry == name) duplicate = true;
        if (!duplicate) names.add(name);
    }
    WiFi.scanDelete();
    String body;
    serializeJson(list, body);
    return send(r, "200 OK", "application/json", body.c_str());
}

bool receive(httpd_req_t *r, char *out, size_t size) {
    while (size) {
        const int n = httpd_req_recv(r, out, size);
        if (n <= 0) return false;
        size -= n;
        out += n;
    }
    return true;
}

// HTTPD serialises these requests. No library endpoint contacts a controller.
esp_err_t presets(httpd_req_t *r) {
    std::string stored;
    if (!library::load(stored)) return error(r, "Local preset storage unavailable.");
    if (r->method == HTTP_POST) {
        if (!r->content_len || r->content_len > library::maxBytes ||
            !header(r, "Content-Type", "application/json"))
            return error(r, "Invalid import or batch too large.");
        std::string request(r->content_len, '\0');
        if (!receive(r, &request[0], request.size())) return error(r, "Incomplete preset request.");
        if (const char *issue = library::change(stored, request)) return error(r, issue);
        if (!library::save(stored)) return error(r, "Could not save the local preset library.");
    }
    return send(r, "200 OK", "application/json", stored.c_str());
}

// Only an application image for this board goes into the inactive OTA slot.
// The marker checks compatibility; the physical code authorises installation.
bool install(httpd_req_t *r) {
    auto *slot = esp_ota_get_next_update_partition(nullptr);
    if (!slot || r->content_len < 4096 || r->content_len > slot->size) return false;
    char buffer[2048 + sizeof(target)] = {};
    esp_ota_handle_t handle;
    if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) return false;
    size_t left = r->content_len, carry = 0;
    bool match = false;
    while (left) {
        size_t n = std::min<size_t>(2048, left);
        if (!receive(r, buffer + carry, n) ||
            (left==r->content_len && (uint8_t(buffer[0])!=0xe9 || buffer[12]!=9 || buffer[13]!=0 ||
              memcmp(buffer+32,"\x32\x54\xcd\xab",4))) ||
            esp_ota_write(handle, buffer + carry, n) != ESP_OK) {
            esp_ota_abort(handle);
            return false;
        }
        size_t total = n + carry;
        if (!match) {
            match = std::search(buffer, buffer + total, target, target + sizeof(target) - 1) != buffer + total;
            carry = std::min(total, sizeof(target) - 2);
            memmove(buffer, buffer + total - carry, carry);
        }
        left -= n;
    }
    if (!match) {
        esp_ota_abort(handle);
        return false;
    }
    return esp_ota_end(handle) == ESP_OK && esp_ota_set_boot_partition(slot) == ESP_OK;
}

esp_err_t route(httpd_req_t *r) {
    if (!localHost(r)) return portalRedirect(r);
    if (r->method == HTTP_GET) {
        if (r->uri[1] == '\0' || r->uri[1] == '?') return send(r, "200 OK", "text/html; charset=utf-8", page);
        const bool controllers = !strcmp(r->uri, "/controllers.js");
        if (controllers || !strcmp(r->uri, "/preset-import.js")) {
            httpd_resp_set_type(r, "text/javascript; charset=utf-8");
            httpd_resp_set_hdr(r, "Cache-Control", "no-store");
            if (controllers) return httpd_resp_send(r, controllersStart, controllersEnd - controllersStart);
            return httpd_resp_send(r, scriptStart, scriptEnd - scriptStart);
        }
        if (!strcmp(r->uri, "/library")) return presets(r);
        if (!strcmp(r->uri,"/diagnostics")) {
            JsonDocument doc;
            doc["version"]=DIAL_VERSION;
            doc["built"]=__DATE__ " " __TIME__;
            doc["board"]="CrowPanel 1.28 ESP32-S3";
            doc["uptimeSeconds"]=esp_timer_get_time()/1000000;
            doc["freeHeap"]=ESP.getFreeHeap();
            doc["minimumHeap"]=ESP.getMinFreeHeap();
            doc["freePsram"]=ESP.getFreePsram();
            doc["flash"]=ESP.getFlashChipSize();
            doc["application"]=ESP.getSketchSize();
            doc["resetReason"]=int(esp_reset_reason());
            doc["wifi"]=WiFi.isConnected();
            auto list=doc["controllers"].to<JsonArray>();
            for (const auto &p:config::active.pages) if (p.device()) {
                const auto s=network::status(p.id);
                auto item=list.add<JsonObject>();
                item["id"]=p.id;
                item["enabled"]=p.enabled;
                item["online"]=s.link==dial::Link::Ready;
                item["duplicate"]=s.duplicate;
                item["jobs"]=s.requests;
                item["failedJobs"]=s.failures;
                item["lastJobMs"]=s.latency;
                item["lc"]=s.name.capabilities;
            }
            String out;
            serializeJson(doc,out);
            return send(r,"200 OK","application/json",out.c_str());
        }
        if (!strcmp(r->uri, "/controllers")) {
            JsonDocument doc;
            JsonArray list = doc.to<JsonArray>();
            for (const auto &p : config::active.pages) {
                if (!p.device()) continue;
                const auto s = network::status(p.id);
                JsonObject item = list.add<JsonObject>();
                item["host"] = p.host;
                item["version"]=std::string(s.name.version);
                item["lc"]=s.name.capabilities;
                item["name"] = std::string(s.name.text);
                item["state"] = !p.enabled ? "Disabled" : s.duplicate ? "Duplicate" :
                                s.link == dial::Link::Ready ? "Online" :
                                s.link == dial::Link::Stale ? "Offline" : "Connecting";
                if (s.address) item["ip"] = IPAddress(s.address).toString();
            }
            String body;
            serializeJson(doc, body);
            return send(r, "200 OK", "application/json", body.c_str());
        }
        if (!strcmp(r->uri, "/device")) {
            JsonDocument info;
            info["url"] = String("http://") + config::hostname + ".local/";
            info["ip"] = WiFi.isConnected() ? WiFi.localIP().toString() : String("");
            info["apIP"] = inSetup() ? WiFi.softAPIP().toString() : String("");
            info["apProtected"] = !config::active.apPassword.empty();
            info["multiple"] = config::multiple;
            String body;
            serializeJson(info, body);
            return send(r, "200 OK", "application/json", body.c_str());
        }
        if (!strcmp(r->uri, "/status")) {
            const char *state = inSetup() ? "Setup hotspot" : ready ? "WLED connected" :
                                WiFi.isConnected() ? "Wi-Fi connected" : "Connecting";
            return send(r, "200 OK", "text/plain", state);
        }
        if (!strcmp(r->uri, "/settings"))
            return send(r, "200 OK", "application/json", config::encode(config::active).c_str());
        return portalRedirect(r);
    }
    // Browsers cannot submit this header cross-origin without a CORS preflight.
    if (!header(r, "X-Dial", "settings")) return error(r, "Use the dial settings page.");
    if (!strcmp(r->uri, "/library")) return presets(r);
    if (!strcmp(r->uri, "/scan")) return networks(r);
    if (!strcmp(r->uri,"/discover")) {
        if (!WiFi.isConnected()) return error(r,"Join Wi-Fi first.");
        JsonDocument doc;
        auto list=doc.to<JsonArray>();
        const int count=MDNS.queryService("wled","tcp");
        for (int i=0;i<count && i<32;++i) {
            const auto ip=MDNS.IP(i);
            if (!uint32_t(ip) || MDNS.port(i)!=80 || ip==WiFi.localIP()) continue;
            auto item=list.add<JsonObject>();
            item["ip"]=ip.toString();
            item["name"]=MDNS.hostname(i);
        }
        String out;
        serializeJson(doc,out);
        return send(r,"200 OK","application/json",out.c_str());
    }
    if (!strcmp(r->uri, "/test")) {
        if (!r->content_len || r->content_len > 96) return error(r, "Enter an IPv4 address or hostname.");
        std::string host(r->content_len, '\0');
        if (!receive(r, &host[0], host.size()) || !config::normalizeHost(host))
            return error(r, "Invalid controller address.");
        network::Status result;
        if (!network::probe(host, result)) return error(r, "Cannot read WLED. Check the address and dial Wi-Fi.");
        JsonDocument doc;
        doc["name"] = result.name.text;
        doc["version"]=result.name.version;
        doc["lc"]=result.name.capabilities;
        doc["ip"] = IPAddress(result.address).toString();
        String body;
        serializeJson(doc, body);
        return send(r, "200 OK", "application/json", body.c_str());
    }
    if (!strcmp(r->uri, "/settings")) {
        if (!r->content_len || r->content_len > config::maxJson || !header(r, "Content-Type", "application/json"))
            return error(r, "Invalid settings file.");
        std::string body(r->content_len, '\0');
        config::Settings next;
        if (!receive(r, &body[0], body.size()) || !config::decode(body, config::active, next))
            return error(r, "Check Wi-Fi, BSSID, dial IP, gateway, subnet, controller addresses and groups.");
        if (next.ssid.empty() && (next.apSsid.empty() || next.apMode == config::Never))
            return error(r, "Enable an access point or configure a Wi-Fi network.");
        if (!config::save(next)) return error(r, "Storage failed. Settings not applied.");
    } else {
        if (!header(r, "X-Dial-Code", code)) {
            vTaskDelay(pdMS_TO_TICKS(500));
            return error(r, "Check the maintenance code on the dial.");
        }
        if (!strcmp(r->uri, "/reset")) {
            if (!library::clear() || !config::save(config::defaults())) return error(r, "Reset failed.");
        } else if (strcmp(r->uri, "/update") || !install(r))
            return error(r, "Invalid or incomplete CrowPanel firmware. Current image retained.");
    }
    send(r, "200 OK", "text/plain", "Restarting");
    vTaskDelay(pdMS_TO_TICKS(750));
    ESP.restart();
    return ESP_OK;
}
}

void begin() {
    snprintf(code, sizeof(code), "%08u", unsigned(esp_random() % 100000000));
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 12288;
    cfg.max_open_sockets = 4;
    cfg.lru_purge_enable = true;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t server = nullptr;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        Serial.println("Settings: server failed");
        return;
    }
    const struct { const char *uri; httpd_method_t method; } routes[] = {
        {"/*", HTTP_GET},
        {"/settings", HTTP_POST}, {"/reset", HTTP_POST}, {"/update", HTTP_POST}, {"/scan", HTTP_POST},
        {"/library", HTTP_POST}, {"/test", HTTP_POST}, {"/discover", HTTP_POST}
    };
    for (const auto &item : routes) {
        httpd_uri_t endpoint{};
        endpoint.uri = item.uri;
        endpoint.handler = route;
        endpoint.method = item.method;
        if (httpd_register_uri_handler(server, &endpoint) != ESP_OK) {
            Serial.println("Settings: route failed");
            return;
        }
    }
    // The HTTP task owns LittleFS, including the first load at boot.
    if (config::multiple && httpd_queue_work(server, [](void *) { library::initialise(); }, nullptr) != ESP_OK)
        Serial.println("All Lights: could not load preset menu");
    Serial.println("Settings: server ready");
}

const char *hotspotName() { return recovery ? config::defaultAP : config::active.apSsid.c_str(); }
bool passwordRequired() { return !recovery && !config::active.apPassword.empty(); }

bool hotspot(bool forced) {
    recovery = forced;
    const auto &s = config::active;
    if (!forced && (s.apSsid.empty() || s.apMode == config::Never)) return false;
    if (!WiFi.softAP(hotspotName(), passwordRequired() ? s.apPassword.c_str() : nullptr,
                     forced ? 1 : s.apChannel, !forced && s.apHidden)) return false;
    wifi_config_t current{};
    if (esp_wifi_get_config(WIFI_IF_AP, &current) != ESP_OK ||
        (current.ap.authmode == WIFI_AUTH_OPEN) == passwordRequired()) {
        WiFi.softAPdisconnect(true);
        Serial.println("Settings: hotspot failed");
        return false;
    }
    setup = true;
    Serial.println(passwordRequired() ? "Settings: protected hotspot ready" : "Settings: open hotspot ready");
    portal::start();
    return true;
}
void stopHotspot() {
    if (WiFi.softAPdisconnect(true)) {
        setup = false;
        portal::stop();
    }
}
bool inSetup() { return setup.load(); }
const char *maintenanceCode() { return code; }
void service(bool synced) { ready = synced; }
}
