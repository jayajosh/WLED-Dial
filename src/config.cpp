#include "config.h"
#include <ArduinoJson.h>
#include <cstring>

namespace config {
static bool ipv4(const std::string &host, uint32_t &address) {
    size_t pos = 0;
    address = 0;
    for (int i = 0; i < 4; ++i) {
        const size_t start = pos;
        int value = 0;
        while (pos < host.size() && host[pos] >= '0' && host[pos] <= '9') {
            value = value * 10 + host[pos++] - '0';
            if (value > 255 || (pos - start > 1 && host[start] == '0')) return false;
        }
        if (start == pos) return false;
        address = (address << 8) | value;
        if (i < 3 && (pos == host.size() || host[pos++] != '.')) return false;
    }
    return pos == host.size();
}

bool validHost(const std::string &host) {
    uint32_t addr;
    if (!ipv4(host, addr)) return false;
    const unsigned first = addr >> 24;
    return first && first != 127 && first < 224;
}

bool parseBssid(const std::string &s, uint8_t *out) {
    if (s.size() != 17) return false;
    unsigned any = 0;
    for (int i = 0; i < 6; ++i) {
        if (i && s[i * 3 - 1] != ':') return false;
        int value = 0;
        for (int j = 0; j < 2; ++j) {
            char c = s[3 * i + j];
            if (c >= 'A' && c <= 'F') c += 'a' - 'A';
            if (c >= '0' && c <= '9') value = value * 16 + c - '0';
            else if (c >= 'a' && c <= 'f') value = value * 16 + c - 'a' + 10;
            else return false;
        }
        out[i] = value;
        any |= value;
    }
    return any && !(out[0] & 1);
}

static bool validAddress(const WifiProfile &p, const std::string &host) {
    uint32_t ip, gateway, mask;
    if (!ipv4(p.ip, ip) || !ipv4(p.gateway, gateway) || !ipv4(p.mask, mask)) return false;
    if (p.dhcp()) return true;
    const uint32_t hosts = ~mask;
    if (!mask || hosts < 3 || (hosts & (hosts + 1)) || !validHost(p.ip) ||
        !validHost(p.gateway) || p.ip == host || ip == gateway || (ip & mask) != (gateway & mask)) return false;
    return (ip & hosts) && (ip & hosts) != hosts &&
           (gateway & hosts) && (gateway & hosts) != hosts;
}

std::string encode(const Settings &s, bool privateStorage) {
    JsonDocument doc;
    auto profile = [&](JsonObject obj, const WifiProfile &p) {
        obj["ssid"] = p.ssid;
        if (privateStorage) obj["password"] = p.password;
        obj["bssid"] = p.bssid;
        obj["ip"] = p.ip;
        obj["gateway"] = p.gateway;
        obj["mask"] = p.mask;
    };
    profile(doc.to<JsonObject>(), s);
    JsonArray extra = doc["extra"].to<JsonArray>();
    for (const auto &p : s.extra) profile(extra.add<JsonObject>(), p);
    doc["apSsid"] = s.apSsid;
    doc["apHidden"] = s.apHidden;
    doc["apChannel"] = s.apChannel;
    doc["apMode"] = s.apMode;
    if (privateStorage) doc["apPassword"] = s.apPassword;
    doc["version"] = 1;
    doc["host"] = s.host;
    doc["name"] = s.name;
    JsonArray links = doc["links"].to<JsonArray>();
    for (const auto &link : s.links) {
        JsonObject item = links.add<JsonObject>();
        item["host"] = link.host;
        item["name"] = link.name;
    }
    doc["display"] = s.display;
    doc["ring"] = s.ring;
    doc["timeout"] = s.timeout;
    doc["brightnessStep"] = s.brightnessStep;
    doc["hueStep"] = s.hueStep;
    doc["presetDelay"] = s.presetDelay;
    doc["reverse"] = s.reverse;
    std::string out;
    if (!doc.overflowed()) serializeJson(doc, out);
    return out;
}

bool decode(const std::string &json, const Settings &previous, Settings &result) {
    JsonDocument doc;
    if (json.empty() || json.size() > maxJson || deserializeJson(doc, json) ||
        !doc["version"].is<int>() || doc["version"].as<int>() != 1 ||
        !doc["reverse"].is<bool>()) return false;
    auto text = [](JsonVariantConst field, size_t limit, std::string &dest) {
        JsonString v = field.as<JsonString>();
        if (!v || v.size() > limit || strlen(v.c_str()) != v.size()) return false;
        dest = v.c_str();
        for (unsigned char c : dest) if (c < 32 || c == 127) return false;
        return true;
    };
    auto number = [&](const char *key, int low, int high, int &dest) {
        if (!doc[key].is<int>()) return false;
        dest = doc[key].as<int>();
        return dest >= low && dest <= high;
    };
    Settings next;
    if (!text(doc["name"], 48, next.name) ||
        !text(doc["host"], 15, next.host) || (!next.host.empty() && !validHost(next.host)) ||
        !number("display", 5, 100, next.display) || !number("ring", 0, 100, next.ring) ||
        !number("timeout", 0, 3600, next.timeout) ||
        !number("brightnessStep", 1, 64, next.brightnessStep) ||
        !number("hueStep", 1, 45, next.hueStep) ||
        !number("presetDelay", 100, 3000, next.presetDelay)) return false;
    next.reverse = doc["reverse"].as<bool>();
    if (!doc["links"].isNull()) {
        JsonArrayConst links = doc["links"].as<JsonArrayConst>();
        if (!links || links.size() > 7) return false;
        for (JsonObjectConst item : links) {
            Shortcut link;
            if (!text(item["host"], 15, link.host) || !validHost(link.host) ||
                link.host == next.host || !text(item["name"], 48, link.name)) return false;
            for (const auto &other : next.links) if (link.host == other.host) return false;
            next.links.push_back(std::move(link));
        }
    }
    auto profile = [&](JsonObjectConst obj, WifiProfile &p) {
        uint8_t mac[6];
        if (!text(obj["ssid"], 32, p.ssid) ||
            (!obj["bssid"].isNull() && !text(obj["bssid"], 17, p.bssid)) ||
            (!p.bssid.empty() && !parseBssid(p.bssid, mac)) ||
            (!obj["ip"].isNull() && !text(obj["ip"], 15, p.ip)) ||
            (!obj["gateway"].isNull() && !text(obj["gateway"], 15, p.gateway)) ||
            (!obj["mask"].isNull() && !text(obj["mask"], 15, p.mask)) ||
            !validAddress(p, next.host)) return false;
        if (!obj["password"].isNull()) {
            if (!text(obj["password"], 63, p.password)) return false;
        } else if (!p.ssid.empty()) {
            const WifiProfile *prior = p.ssid == previous.ssid ? &previous : nullptr;
            for (const auto &old : previous.extra) if (old.ssid == p.ssid) prior = &old;
            if (!prior) return false;
            p.password = prior->password;
        }
        return p.password.empty() || (p.password.size() >= 8 && !p.ssid.empty());
    };
    if (!profile(doc.as<JsonObjectConst>(), next)) return false;
    if (!doc["extra"].isNull()) {
        JsonArrayConst extra = doc["extra"].as<JsonArrayConst>();
        if (!extra || extra.size() > 3 || (extra.size() && next.ssid.empty())) return false;
        for (JsonObjectConst obj : extra) {
            WifiProfile p;
            if (!profile(obj, p) || p.ssid.empty() || p.ssid == next.ssid) return false;
            for (const auto &other : next.extra) if (p.ssid == other.ssid) return false;
            next.extra.push_back(std::move(p));
        }
    }
    next.apSsid = previous.apSsid;
    if (!doc["apSsid"].isNull()) {
        if (!text(doc["apSsid"], 32, next.apSsid) || !doc["apHidden"].is<bool>() ||
            !number("apChannel", 1, 13, next.apChannel) ||
            !number("apMode", AtBoot, Temporary, next.apMode)) return false;
        next.apHidden = doc["apHidden"].as<bool>();
        if (doc["apPassword"].isNull()) next.apPassword = previous.apPassword;
        else if (!text(doc["apPassword"], 63, next.apPassword) ||
                 (!next.apPassword.empty() && next.apPassword.size() < 8)) return false;
    }
    result = std::move(next);
    return true;
}
}
