#pragma once

#include <string>
#include <memory>
#include <ArduinoJson.h>
#include "dial.h"

namespace library {
constexpr size_t maxBytes = 96 * 1024;
constexpr char empty[] = R"({"version":1,"revision":0,"items":[]})";

// A failed change leaves the previous library intact. Returns an error or nullptr.
const char *change(std::string &stored, const std::string &request);

// The live catalogue is immutable. Only the menu names move to the UI;
// workers resolve a selection against the same revision and fresh WLED JSON.
JsonDocument document();
class Catalog {
public:
    bool decode(const std::string &stored, dial::Presets &menu);
    uint32_t revision() const { return data["revision"].as<uint32_t>(); }
    std::string patch(int position, JsonObjectConst live, int device=0) const;
private:
    JsonDocument data = document();
};
void initialise();
bool takeMenu(uint32_t &revision, dial::Presets &menu);
std::shared_ptr<const Catalog> current();
bool load(std::string &stored);
bool save(const std::string &stored);
bool clear();
}
