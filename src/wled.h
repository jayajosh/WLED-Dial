#pragma once

#include <stddef.h>
#include "dial.h"

namespace wled {

struct DeviceName {
    char text[65] = {};
    char version[24] = {};
    uint8_t capabilities=0;
};

bool parseName(const char *body, size_t length, DeviceName &name);
bool parsePresets(const char *body, size_t length, dial::Presets &list);
bool parseState(const char *body, size_t length, dial::Light &state, std::string *snapshot = nullptr);
std::string restorePatch(const std::string &before, const std::string &current);
bool acknowledged(const char *body, size_t length);
// Returns zero for a read, invalid edit or insufficient output space.
size_t patch(const dial::Request &request, char *out, size_t capacity);

}  // namespace wled
