#include "config.h"
#include <ArduinoJson.h>
#include <algorithm>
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

bool normalizeHost(std::string &host) {
    if (host.empty() || host.size() > 96) return false;
    if (validHost(host)) return true;
    if (host.back() == '.') host.pop_back();
    size_t length = 0;
    bool letter = false;
    char previous = 0;
    for (char &c : host) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c == '.') {
            if (!length || previous == '-') return false;
            length = 0;
        } else {
            if (c >= 'a' && c <= 'z') letter = true;
            else if (!(c >= '0' && c <= '9') && !(length && c == '-')) return false;
            if (++length > 63) return false;
        }
        previous = c;
    }
    if (!letter || !length || previous == '-' || host == "localhost") return false;
    // Do not accept alternate numeric IP representations interpreted by
    // browsers and some resolvers (e.g. a single hexadecimal integer).
    const size_t last = host.size() - length;
    return host.find_first_not_of("0123456789", last) != std::string::npos &&
           !(host.compare(last, 2, "0x") == 0 &&
             host.find_first_not_of("0123456789abcdef", last + 2) == std::string::npos);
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

static bool validAddress(const WifiProfile &p, const Settings &settings) {
    uint32_t ip, gateway, mask;
    if (!ipv4(p.ip, ip) || !ipv4(p.gateway, gateway) || !ipv4(p.mask, mask)) return false;
    if (p.dhcp()) return true;
    const uint32_t hosts = ~mask;
    if (!mask || hosts < 3 || (hosts & (hosts + 1)) || !validHost(p.ip) ||
        !validHost(p.gateway) || ip == gateway || (ip & mask) != (gateway & mask)) return false;
    for (const auto &page : settings.pages) if (page.host == p.ip) return false;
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
    doc["version"] = 3;
    JsonArray pages = doc["pages"].to<JsonArray>();
    for (const auto &p : s.pages) {
        JsonObject item = pages.add<JsonObject>();
        item["id"] = p.id;
        if (p.hidden) item["hidden"]=true;
        if (!p.id) continue;
        item["name"] = p.name;
        if (p.device()) {
            item["host"] = p.host;
            item["enabled"] = p.enabled;
            item["all"] = p.all;
        } else {
            item["members"] = p.members;
            for (int i=0;i<maxDevices;++i) if (p.segments[i]>=0)
                item["segments"][std::to_string(i+1)]=p.segments[i];
        }
    }
    doc["display"] = s.display;
    doc["ring"] = s.ring;
    doc["timeout"] = s.timeout;
    doc["wakePage"] = s.wakePage;
    // Keep the saved record readable by v0.7.7, which rejects mode IDs above 2.
    if (privateStorage && s.wakeMode == 3) {
        doc["wakeMode"] = 0;
        doc["wakeTemperature"] = true;
    } else doc["wakeMode"] = s.wakeMode;
    doc["brightnessStep"] = s.brightnessStep;
    doc["wakeGroup"] = s.wakeGroup;
    doc["groupRelative"] = s.relative;
    doc["favourites"] = s.favourites;
    doc["hiddenNames"] = s.hiddenNames;
    doc["colourStep"] = s.colourStep;
    doc["dimAfter"]=s.dimAfter;
    doc["modeOrder"]=s.modeOrder;
    doc["pressAction"]=s.pressAction;
    doc["tapAction"]=s.tapAction;
    doc["accelerate"]=s.accelerate;
    doc["rememberPage"]=s.rememberPage;
    doc["invertSwipe"]=s.invertSwipe;
    doc["advanced"]=s.advanced;
    doc["palettePage"]=s.palettePage;
    doc["extraPages"]=s.extraPages;
    doc["palettePresets"]=s.palettePresets;
    doc["startAtWake"]=s.startAtWake;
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
        !doc["version"].is<int>() ||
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
    const int version = doc["version"].as<int>();
    if (version < 1 || version > 3) return false;
    if (!number("display", 5, 100, next.display) || !number("ring", 0, 100, next.ring) ||
        !number("timeout", 0, 3600, next.timeout) ||
        !number("brightnessStep", 1, version < 3 ? 64 : 10, next.brightnessStep) ||
        !number("hueStep", 1, 45, next.hueStep) ||
        !number("presetDelay", 100, 3000, next.presetDelay)) return false;
    // Formats 1 and 2 stored increments out of 255, even for values under 10.
    if (version < 3)
        next.brightnessStep = std::max(1, std::min(10, (next.brightnessStep * 100 + 127) / 255));
    next.reverse = doc["reverse"].as<bool>();
    if ((!doc["groupRelative"].isUnbound() && !doc["groupRelative"].is<bool>()) ||
        (!doc["favourites"].isUnbound() && !text(doc["favourites"],512,next.favourites)) ||
        (!doc["hiddenNames"].isUnbound() && !text(doc["hiddenNames"],512,next.hiddenNames)) ||
        (!doc["colourStep"].isUnbound() && !number("colourStep",1,25,next.colourStep))) return false;
    next.relative = doc["groupRelative"] | false;
    if (!doc["modeOrder"].isUnbound()) {
        if (!text(doc["modeOrder"],9,next.modeOrder)) return false;
        for (size_t i=0;i<next.modeOrder.size();++i)
            if (std::string("htpsefacg").find(next.modeOrder[i])==std::string::npos ||
                next.modeOrder.find(next.modeOrder[i])!=i) return false;
    }
    for (auto key:{"accelerate","rememberPage","invertSwipe","advanced","startAtWake"})
        if (!doc[key].isUnbound() && !doc[key].is<bool>()) return false;
    next.accelerate=doc["accelerate"] | false;
    next.rememberPage=doc["rememberPage"] | false;
    next.invertSwipe=doc["invertSwipe"] | false;
    next.advanced=doc["advanced"] | true;
    if (!doc["palettePage"].isUnbound() && !number("palettePage",0,1,next.palettePage)) return false;
    if (!doc["palettePresets"].isUnbound() && !text(doc["palettePresets"],512,next.palettePresets)) return false;
    if (!doc["extraPages"].isUnbound()) {
        if (!text(doc["extraPages"],8,next.extraPages)) return false;
        for (size_t i=0;i<next.extraPages.size();++i)
            if (!strchr("qxtseacg",next.extraPages[i]) || next.extraPages.find(next.extraPages[i])!=i)
                return false;
    }
    next.startAtWake=doc["startAtWake"] | false;
    if ((!doc["dimAfter"].isUnbound() && !number("dimAfter",0,3600,next.dimAfter)) ||
        (!doc["pressAction"].isUnbound() && !number("pressAction",0,3,next.pressAction)) ||
        (!doc["tapAction"].isUnbound() && !number("tapAction",0,3,next.tapAction))) return false;
    if (!doc["wakeGroup"].isUnbound()) {
        if (!doc["wakeGroup"].is<bool>()) return false;
        next.wakeGroup = doc["wakeGroup"].as<bool>();
    }
    if (version == 1) {
        auto legacy = [&](JsonObjectConst obj, bool optional) {
            Page p{int(next.pages.size())};
            if (!text(obj["name"], 48, p.name) || !text(obj["host"], 15, p.host)) return false;
            if (optional && p.host.empty()) return true;
            if (!validHost(p.host)) return false;
            next.pages.push_back(p);
            return true;
        };
        if (!legacy(doc.as<JsonObjectConst>(), true)) return false;
        if (!doc["links"].isNull()) {
            JsonArrayConst links = doc["links"].as<JsonArrayConst>();
            if (!links || links.size() > 7) return false;
            for (JsonObjectConst item : links) if (!legacy(item, false)) return false;
        }
    } else {
        // Older saves may contain the retired group mode. Never restore it.
        if (!doc["relative"].isUnbound() && !doc["relative"].is<bool>()) return false;
        JsonArrayConst pages = doc["pages"].as<JsonArrayConst>();
        if (!pages || pages.size() > maxDevices + maxGroups + 1) return false;
        next.pages.clear();
        for (JsonObjectConst item : pages) {
            if (!item["id"].is<int>()) return false;
            Page p(item["id"].as<int>());
            if (!item["hidden"].isUnbound() && !item["hidden"].is<bool>()) return false;
            p.hidden=item["hidden"] | false;
            if (p.id < 0 || p.id > maxDevices + maxGroups ||
                (p.id && !text(item["name"], 48, p.name))) return false;
            if (p.device()) {
                if (!text(item["host"], 96, p.host) || !normalizeHost(p.host) ||
                    !item["enabled"].is<bool>() || !item["all"].is<bool>()) return false;
                p.enabled = item["enabled"].as<bool>();
                p.all = item["all"].as<bool>();
            } else if (p.id) {
                if (!item["members"].is<unsigned>() || p.name.find_first_not_of(' ') == std::string::npos)
                    return false;
                p.members = item["members"].as<unsigned>();
                if (!p.members) return false;
                if (!item["segments"].isUnbound()) {
                    if (!item["segments"].is<JsonObjectConst>()) return false;
                    for (JsonPairConst entry:item["segments"].as<JsonObjectConst>()) {
                        const int i=*entry.key().c_str()-'1';
                        if (entry.key().size()!=1 || i<0 || i>=maxDevices || !(p.members&(1U<<i)) ||
                            !entry.value().is<uint8_t>()) return false;
                        p.segments[i]=entry.value().as<int>();
                    }
                }
            }
            next.pages.push_back(std::move(p));
        }
    }
    unsigned seen = 0, devices = 0;
    for (const auto &p : next.pages) {
        if (seen & (1U << p.id)) return false;
        seen |= 1U << p.id;
        devices |= p.deviceMask();
        for (const auto &q : next.pages)
            if (p.id != q.id && p.device() && p.host == q.host) return false;
    }
    if (!(seen & 1)) return false;
    if ((!doc["wakePage"].isUnbound() && !number("wakePage", 0, 2 * maxDevices, next.wakePage)) ||
        (!doc["wakeMode"].isUnbound() && !number("wakeMode", 0, 3, next.wakeMode)) ||
        !(seen & (1U << next.wakePage))) return false;
    if (doc["wakeTemperature"] == true && next.wakeMode == 0) next.wakeMode = 3;
    for (const auto &p : next.pages) if (p.members & ~devices) return false;
    auto profile = [&](JsonObjectConst obj, WifiProfile &p) {
        uint8_t mac[6];
        if (!text(obj["ssid"], 32, p.ssid) ||
            (!obj["bssid"].isNull() && !text(obj["bssid"], 17, p.bssid)) ||
            (!p.bssid.empty() && !parseBssid(p.bssid, mac)) ||
            (!obj["ip"].isNull() && !text(obj["ip"], 15, p.ip)) ||
            (!obj["gateway"].isNull() && !text(obj["gateway"], 15, p.gateway)) ||
            (!obj["mask"].isNull() && !text(obj["mask"], 15, p.mask)) ||
            !validAddress(p, next)) return false;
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
