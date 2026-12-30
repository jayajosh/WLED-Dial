#include "wled.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace wled {
namespace {

// ArduinoJson stops at the first closing brace. Reject trailing non-whitespace
// as well as incomplete JSON before allowing any edits.
struct Body {
    const char *cursor;
    const char *end;

    int read() { return cursor == end ? -1 : static_cast<unsigned char>(*cursor++); }

    bool finished() {
        while (cursor != end) {
            const char c = *cursor++;
            if (c != ' ' && c != '\r' && c != '\n' && c != '\t') return false;
        }
        return true;
    }
};

void primary(JsonVariantConst main, JsonArrayConst segments, dial::Light &state) {
    if (!main.is<uint8_t>()) return;
    JsonObjectConst segment;
    for (JsonObjectConst candidate : segments) {
        if (!candidate["id"].is<uint8_t>() || candidate["id"] != main) continue;
        if (segment) return; // ambiguous main segment
        segment = candidate;
    }
    if (!segment || segment["stop"] == 0 || segment["frz"].as<bool>()) return;
    // WLED includes a placeholder cct even on RGB-only strips. Only
    // explicit tunable-white support authorises temperature writes.
    if (!segment["lc"].isUnbound()) {
        if (!segment["lc"].is<uint8_t>()) return;
        const int caps = segment["lc"];
        if ((caps & 4) && segment["cct"].is<uint8_t>()) {
            state.cctSegment = main.as<int>();
            state.cct = segment["cct"];
        }
        if (!(caps & 1)) return;
    }
    JsonArrayConst channels = segment["col"][0].as<JsonArrayConst>();
    if (channels.size() != 3 && channels.size() != 4) return;
    for (JsonVariantConst channel : channels)
        if (!channel.is<uint8_t>()) return;
    state.segment = main.as<int>();
    if (segment["fx"].is<uint8_t>()) state.effect = segment["fx"].as<int>();
    if (segment["pal"].is<uint8_t>()) state.palette = segment["pal"].as<int>();
    state.rgb = {channels[0].as<uint8_t>(), channels[1].as<uint8_t>(),
                 channels[2].as<uint8_t>()};
    if (channels.size() == 4) state.white = channels[3].as<int>();
}

}  // namespace

bool parseName(const char *body, size_t length, DeviceName &name) {
    if (!body || !length) return false;
    Body input{body, body + length};
    JsonDocument filter, doc;
    filter["name"] = true;
    filter["ver"]=true;
    filter["leds"]["lc"]=true;
    if (filter.overflowed() || deserializeJson(doc, input, DeserializationOption::Filter(filter)) ||
        !input.finished()) return false;
    const JsonString value = doc["name"].as<JsonString>();
    if (!value.size() || value.size() >= sizeof(name.text)) return false;
    bool visible = false;
    for (size_t i = 0; i < value.size(); ++i) {
        const unsigned char c = value.c_str()[i];
        if (c < 32 || c == 127) return false;
        if (c != ' ') visible = true;
    }
    if (!visible) return false;
    memcpy(name.text, value.c_str(), value.size() + 1);
    name.capabilities=doc["leds"]["lc"] | 0;
    const char *version=doc["ver"] | "";
    if (strlen(version)<sizeof(name.version) && strspn(version,"0123456789.-")==strlen(version))
        strcpy(name.version,version);
    return true;
}

bool parsePresets(const char *body, size_t length, dial::Presets &list) {
    if (!body || !length) return false;
    Body input{body, body + length};
    JsonDocument filter, doc;
    filter["*"]["n"] = true;  // discard effects, commands and playlist contents
    if (filter.overflowed() || deserializeJson(doc, input, DeserializationOption::Filter(filter)) ||
        !input.finished() || !doc.is<JsonObject>()) return false;
    list.clear();
    // WLED uses sparse string keys, not array indexes. 0 is a sentinel,
    // 255 is the temporary preset. Never expose either.
    for (int id = 1; id <= 250; ++id) {
        char key[4];
        snprintf(key, sizeof(key), "%d", id);
        JsonObjectConst preset = doc[key].as<JsonObjectConst>();
        if (!preset) continue;
        const char *name = preset["n"] | "";
        std::string text(name);
        for (char &c : text) if (static_cast<unsigned char>(c) < 32) c = ' ';
        if (text.find_first_not_of(' ') == std::string::npos) text = std::string("Preset ") + key;
        list.push_back({id, std::move(text)});
    }
    return true;
}

bool parseState(const char *body, size_t length, dial::Light &state, std::string *snapshot) {
    if (!body || !length) return false;
    Body input{body, body + length};
    JsonDocument filter, doc;
    // Only these light properties may be replayed on undo. Never copy
    // preset-management commands, sync settings or the raw API response.
    for (auto key : {"on", "bri", "mainseg", "ps", "pl", "transition"}) filter[key] = true;
    for (auto key : {"id", "start", "stop", "startY", "stopY", "grp", "spc", "of",
                     "on", "bri", "cct", "col", "fx", "pal", "sx", "ix", "sel", "rev",
                     "mi", "rY", "mY", "tp", "frz", "c1", "c2", "c3", "o1", "o2", "o3",
                     "m12", "si", "bm", "n", "set", "lc"}) filter["seg"][0][key] = true;
    if (filter.overflowed() || deserializeJson(doc, input, DeserializationOption::Filter(filter)) ||
        !input.finished() || !doc["on"].is<bool>() || !doc["bri"].is<uint8_t>() ||
        doc["bri"].as<int>() == 0) return false;

    dial::Light sample;
    sample.on = doc["on"].as<bool>();
    sample.brightness = doc["bri"].as<uint8_t>();
    if (doc["ps"].is<int>()) sample.preset = doc["ps"].as<int>();
    if (doc["pl"].is<int>() && doc["pl"].as<int>() > 0) sample.preset = doc["pl"].as<int>();
    primary(doc["mainseg"], doc["seg"].as<JsonArrayConst>(), sample);
    if (snapshot) {
        snapshot->clear();
        for (JsonObject segment : doc["seg"].as<JsonArray>()) segment.remove("lc");
        // Direct preset marker preserves the selection without re-running
        // preset commands. A running playlist instead needs a fresh recall.
        doc.remove("ps");
        if (sample.preset > 0 && sample.preset <= 250)
            doc[(doc["pl"] | -1) > 0 ? "ps" : "pd"] = sample.preset;
        doc.remove("pl");
        if (doc.overflowed()) return false;
        serializeJson(doc, *snapshot);
    }
    state = sample;
    return true;
}

std::string restorePatch(const std::string &before, const std::string &current) {
    JsonDocument saved, live;
    if (deserializeJson(saved, before) || deserializeJson(live, current)) return {};
    JsonArray segments = saved["seg"].as<JsonArray>();
    if (!segments || !segments.size()) return {};
    bool present[256] = {};
    for (JsonObjectConst s : segments) {
        if (!s["id"].is<uint8_t>()) return {};
        present[s["id"].as<uint8_t>()] = true;
    }
    // A preset can introduce segments. Remove only IDs absent before recall.
    for (JsonObjectConst s : live["seg"].as<JsonArrayConst>()) {
        if (!s["id"].is<uint8_t>()) continue;
        const uint8_t id = s["id"].as<uint8_t>();
        if (!present[id]) {
            JsonObject extra = segments.add<JsonObject>();
            extra["id"] = id;
            extra["stop"] = 0;
        }
    }
    saved["udpn"]["nn"] = true;
    if (saved.overflowed()) return {};
    std::string output;
    serializeJson(saved, output);
    return output;
}

bool acknowledged(const char *body, size_t length) {
    if (!body || !length || length > 512) return false;
    Body input{body, body + length};
    JsonDocument doc;
    return !deserializeJson(doc, input) && input.finished() &&
           doc["success"].is<bool>() && doc["success"].as<bool>();
}

size_t patch(const dial::Request &request, char *out, size_t capacity) {
    using dial::Kind;
    const dial::Light &light = request.value;
    int n = 0;
    switch (request.kind) {
        case Kind::Power:
            n = snprintf(out, capacity, "{\"on\":%s,%s\"udpn\":{\"nn\":true}}",
                         light.on ? "true" : "false", request.immediate ? "\"tt\":0,\"v\":true," : "");
            break;
        case Kind::Brightness:
            if (!light.brightness) return 0;
            // WLED remembers bri while off. Include the level even on the
            // final downward click so coalesced turns keep the same memory.
            if (request.setPower)
                n = snprintf(out, capacity, "{\"on\":%s,\"bri\":%d,\"udpn\":{\"nn\":true}}",
                             light.on ? "true" : "false", light.brightness);
            else n = snprintf(out, capacity, "{\"bri\":%d,\"udpn\":{\"nn\":true}}", light.brightness);
            break;
        case Kind::Preset:
            if (light.preset < 1 || light.preset > 250) return 0;
            n = snprintf(out, capacity, "{\"ps\":%d,\"udpn\":{\"nn\":true}}", light.preset);
            break;
        case Kind::Temperature:
            if (light.cctSegment < 0 || light.cctSegment > 255 || light.cct < 0 || light.cct > 255)
                return 0;
            n = snprintf(out, capacity, "{\"seg\":[{\"id\":%d,\"cct\":%d}],\"udpn\":{\"nn\":true}}",
                         light.cctSegment, light.cct);
            break;
        case Kind::Colour:
        case Kind::RevertColour: {
            if (light.segment < 0 || light.segment > 255 || light.white < -1 || light.white > 255)
                return 0;
            char white[5] = {};
            char effect[16] = {}, palette[16] = {};
            const int fx = request.kind == Kind::Colour ? 0 : light.effect;
            const int pal = request.kind == Kind::Colour ? 0 : light.palette;
            if (fx >= 0) snprintf(effect, sizeof(effect), "\"fx\":%d,", fx);
            if (pal >= 0) snprintf(palette, sizeof(palette), "\"pal\":%d,", pal);
            if (light.white >= 0) snprintf(white, sizeof(white), ",%d", light.white);
            n = snprintf(out, capacity,
                         "{\"seg\":[{\"id\":%d,%s%s\"col\":[[%d,%d,%d%s]]}],\"udpn\":{\"nn\":true}}",
                         light.segment, effect, palette, light.rgb.r, light.rgb.g, light.rgb.b, white);
            break;
        }
        default: return 0;
    }
    return n > 0 && static_cast<size_t>(n) < capacity ? n : 0;
}

}  // namespace wled
