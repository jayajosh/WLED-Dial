#include "library.h"

#include <ArduinoJson.h>
#include <cctype>
#include <cstring>
#include <strings.h>
#include <vector>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#endif

namespace library {
namespace {
#ifdef ARDUINO_ARCH_ESP32
// A large import must leave internal RAM available for Wi-Fi and display DMA.
struct ExternalRam : ArduinoJson::Allocator {
    void *allocate(size_t size) override { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM); }
    void deallocate(void *ptr) override { heap_caps_free(ptr); }
    void *reallocate(void *ptr, size_t size) override {
        return heap_caps_realloc(ptr, size, MALLOC_CAP_SPIRAM);
    }
} allocator;
#endif

bool text(JsonVariantConst value) {
    const JsonString s = value.as<JsonString>();
    if (!s || !s.size() || s.size() > 96 || strlen(s.c_str()) != s.size()) return false;
    bool visible = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = s.c_str()[i];
        if (c < 32 || c == 127) return false;
        visible |= c != ' ';
    }
    return visible;
}

bool colours(JsonArrayConst list) {
    if (!list.size() || list.size() > 3) return false;
    for (JsonArrayConst colour : list) {
        if (colour.size() != 3 && colour.size() != 4) return false;
        for (JsonVariantConst channel : colour) if (!channel.is<uint8_t>()) return false;
    }
    return true;
}

// This is a lighting-only storage format, not a WLED command document.
// Effects and palettes are identified by name, never a device-specific index.
bool segment(JsonObjectConst part) {
    if (!part.size()) return false;
    for (JsonPairConst p : part) {
        const auto k = p.key();
        const auto v = p.value();
        if (k == "col") {
            if (!colours(v.as<JsonArrayConst>())) return false;
        } else if (k == "fx" || k == "pal") {
            if (!text(v)) return false;
        } else if (k == "on" || k == "o1" || k == "o2" || k == "o3") {
            if (!v.is<bool>()) return false;
        } else if (k == "cct") {
            if (!v.is<unsigned>() || (v.as<unsigned>() > 255 &&
                (v.as<unsigned>() < 1900 || v.as<unsigned>() > 10091))) return false;
        } else if (k == "bri" || k == "sx" || k == "ix" || k == "c1" || k == "c2" ||
                   k == "c3" || k == "si" || k == "bm") {
            if (!v.is<uint8_t>() || (k == "c3" && v.as<int>() > 31) ||
                (k == "si" && v.as<int>() > 3)) return false;
        } else return false;
    }
    return true;
}

bool valid(JsonObjectConst item) {
    if (!text(item["name"])) return false;
    bool lighting = false;
    for (JsonPairConst p : item) {
        const auto k = p.key();
        const auto v = p.value();
        if (k == "name") continue;
        if (k=="enabled") {
            if (!v.is<bool>()) return false;
            continue;
        }
        if (k=="targets") {
            if (!v.is<uint8_t>() || !v.as<int>()) return false;
            continue;
        }
        if (k=="levels") {
            if (!v.is<JsonObjectConst>()) return false;
            for (JsonPairConst level:v.as<JsonObjectConst>())
                if (level.key().size()!=1 || *level.key().c_str()<'1' || *level.key().c_str()>'8' ||
                    !level.value().is<uint8_t>()) return false;
            continue;
        }
        if (k == "transition") {
            if (!v.is<unsigned>() || v.as<unsigned>() > 655) return false;
            continue;
        }
        if (k == "seg") {
            JsonArrayConst segments = v.as<JsonArrayConst>();
            if (!segments.size() || segments.size() > 32) return false;
            for (JsonObjectConst s : segments) if (!segment(s)) return false;
        } else if (k == "on") {
            if (!v.is<bool>()) return false;
        } else if (k == "bri") {
            if (!v.is<uint8_t>()) return false;
        } else return false;
        lighting = true;
    }
    return lighting;
}

int resolve(JsonArrayConst list, const char *name) {
    if (!name || !strncasecmp(name, "RSVD", 4) || !strncasecmp(name, "reserved", 8) ||
        (!strncasecmp(name, "custom ", 7) && std::isdigit(static_cast<unsigned char>(name[7]))))
        return -1;
    int found = -1, index = 0;
    for (JsonVariantConst entry : list) {
        if (entry == name) {
            if (found >= 0 || index > 255) return -1;
            found = index;
        }
        ++index;
    }
    return found;
}

// Same destination checks as AllLights.patch in preset_import.js. Always
// build from lighting fields: never forward a source ID, layout or command.
bool mapSegment(JsonObjectConst src, JsonObjectConst target, JsonObjectConst live,
                size_t index, JsonObject out) {
    if (target["frz"].as<bool>()) return false;
    out["id"] = target["id"];
    const auto leds = live["info"]["leds"];
    const int lc = target["lc"] | (leds["seglc"][index] | (leds["lc"] | -1));
    const bool rgb = lc < 0 || (lc & 1);
    const bool white = lc < 0 ? leds["wv"].as<bool>() : (lc & 2);
    const bool cct = lc < 0 ? leds["cct"].as<bool>() : (lc & 4);
    for (JsonArrayConst c : src["col"].as<JsonArrayConst>()) {
        if ((!rgb && (c[0].as<int>() || c[1].as<int>() || c[2].as<int>())) ||
            (!white && c[3].as<int>())) return false;
        JsonArray channels = out["col"].add<JsonArray>();
        for (size_t i = 0; i < c.size() && (white || i < 3); ++i) channels.add(c[i]);
    }
    if (const char *fx = src["fx"]) {
        const int id = resolve(live["effects"].as<JsonArrayConst>(), fx);
        if (id < 0) return false;
        if (!strncasecmp(fx, "2D", 2) && !std::isalnum(static_cast<unsigned char>(fx[2])) &&
            fx[2] != '_' && (!target["startY"].is<int>() || !target["stopY"].is<int>() ||
            target["stopY"].as<long long>() - target["startY"].as<int>() <= 1)) return false;
        out["fx"] = id;
    }
    if (const char *pal = src["pal"]) {
        const int id = resolve(live["palettes"].as<JsonArrayConst>(), pal);
        if (id < 0 || (!rgb && id)) return false;
        out["pal"] = id;
    }
    for (const char *key : {"on", "bri", "sx", "ix"})
        if (!src[key].isUnbound()) out[key] = src[key];
    if (!src["cct"].isUnbound()) {
        if (cct) out["cct"] = src["cct"];
        else if (src["col"].isNull() || (src["cct"] != 127 && src["cct"] != 128)) return false;
    }
    for (const char *key : {"c1", "c2", "c3", "o1", "o2", "o3", "si", "bm"}) {
        if (src[key].isUnbound()) continue;
        if (!target[key].isUnbound()) out[key] = src[key];
        else if (src[key].as<bool>()) return false;
    }
    return out.size() > 1;
}
}

JsonDocument document() {
#ifdef ARDUINO_ARCH_ESP32
    return JsonDocument(&allocator);
#else
    return JsonDocument();
#endif
}

bool Catalog::decode(const std::string &stored, dial::Presets &menu) {
    if (stored.size() > maxBytes || deserializeJson(data, stored) || data["version"].as<int>() != 1 ||
        !data["revision"].is<uint32_t>() || !data["items"].is<JsonArray>() ||
        data["items"].size() > 250) return false;
    dial::Presets names;
    names.reserve(data["items"].size());
    int position=0;
    for (JsonObjectConst item : data["items"].as<JsonArrayConst>()) {
        if (!valid(item)) return false;
        ++position;
        if (item["enabled"]!=false) names.emplace_back(position, item["name"].as<const char *>(),item["targets"] | 0U);
    }
    menu = std::move(names);
    return true;
}

std::string Catalog::patch(int position, JsonObjectConst live, int device) const {
    const auto items = data["items"].as<JsonArrayConst>();
    const auto state = live["state"];
    if (position < 1 || size_t(position) > items.size() || !state["on"].is<bool>() ||
        !state["bri"].is<uint8_t>() || !live["info"]["leds"].is<JsonObjectConst>() ||
        live["info"]["live"].as<bool>()) return {};
    const auto item = items[position - 1];
    if (item["enabled"]==false || (item["targets"].is<int>() &&
        (device<1 || device>8 || !(item["targets"].as<int>() & (1<<(device-1)) )))) return {};
    auto body = document();
    body["udpn"]["nn"] = true;
    for (const char *key : {"on", "bri"}) if (!item[key].isUnbound()) body[key] = item[key];
    auto overrideLevel=item["levels"][std::to_string(device)];
    if (overrideLevel.is<uint8_t>()) body["bri"]=overrideLevel;
    if (!item["transition"].isUnbound()) body["tt"] = item["transition"];
    const auto parts = item["seg"].as<JsonArrayConst>();
    if (parts.size()) {
        bool seen[256] = {};
        size_t index = 0;
        JsonArray segments = body["seg"].to<JsonArray>();
        for (JsonObjectConst target : state["seg"].as<JsonArrayConst>()) {
            if (target["stop"] == 0) continue;
            if (!target["id"].is<uint8_t>() || index >= 32) return {};
            const int id = target["id"];
            if (seen[id] || (parts.size() > 1 && index >= parts.size())) return {};
            seen[id] = true;
            if (!mapSegment(parts[parts.size() == 1 ? 0 : index], target, live, index,
                            segments.add<JsonObject>())) return {};
            ++index;
        }
        if (!index || (parts.size() != 1 && index != parts.size())) return {};
    }
    std::string result;
    if (body.overflowed() || serializeJson(body, result) != measureJson(body)) return {};
    return result;
}

const char *change(std::string &stored, const std::string &request) {
    auto doc = document(), action = document();
    if (stored.size() > maxBytes || deserializeJson(doc, stored) || doc["version"].as<int>() != 1 ||
        !doc["revision"].is<uint32_t>() || !doc["items"].is<JsonArray>())
        return "Could not read the local library.";
    if (request.size() > maxBytes || deserializeJson(action, request) ||
        !action["revision"].is<uint32_t>()) return "Invalid library request.";
    const uint32_t revision = doc["revision"];
    if (action["revision"].as<uint32_t>() != revision) return "Library changed. Reload before saving.";
    JsonArray items = doc["items"].as<JsonArray>();
    if (action["replace"].is<JsonArray>() && action.size()==3 && action["confirmed"]==true) {
        if (action["replace"].size()>250 || !doc["items"].set(action["replace"])) return "Library too large.";
        items=doc["items"].as<JsonArray>();
    } else if (action["import"].is<JsonArray>() && action.size() == 2) {
        JsonArrayConst batch = action["import"].as<JsonArrayConst>();
        if (!batch.size() || items.size() + batch.size() > 250) return "Choose 1–250 presets within the library limit.";
        for (JsonObjectConst item : batch) {
            if (!valid(item) || !items.add(item)) return "Invalid or oversized preset.";
        }
    } else {
        if (!action["confirmed"].is<bool>() || !action["confirmed"].as<bool>() ||
            !action["index"].is<unsigned>() || action["index"].as<unsigned>() >= items.size())
            return "Confirm the change to this local preset.";
        const unsigned index = action["index"];
        if (action.size() == 4 && action["remove"].is<bool>() && action["remove"].as<bool>()) {
            items.remove(index);
        } else if (action.size() == 4 && valid(action["edit"].as<JsonObjectConst>())) {
            if (!items[index].set(action["edit"])) return "Preset too large.";
        } else return "Invalid local preset.";
    }
    std::vector<const char *> names;
    for (JsonObjectConst item : items) {
        if (!valid(item)) return "Invalid local preset.";
        const char *name = item["name"];
        for (const char *existing : names)
            if (!strcasecmp(existing, name)) return "Choose a unique local preset name.";
        names.push_back(name);
    }
    doc["revision"] = revision + 1;
    const size_t size = measureJson(doc);
    if (doc.overflowed() || size > maxBytes) return "Library full. Remove a preset or import fewer.";
    std::string updated;
    updated.reserve(size);
    if (serializeJson(doc, updated) != size || updated.size() != size) return "Could not prepare library.";
    stored.swap(updated);
    return nullptr;
}
}
