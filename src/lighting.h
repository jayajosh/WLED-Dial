#pragma once
#include "dial.h"
#include <ArduinoJson.h>

namespace lighting {
// Network tasks publish immutable snapshots. Only POD values travel through
// FreeRTOS queues. The model never retains pointers into HTTP buffers.
struct Data {
    JsonDocument state, effects, palettes, parameters, previews;
    bool mismatch=false;
    Data();
};
struct Choice {
    int segment = -1, value = -1, colour = 0;
    int customPage = -1;
    char key[12] = {}, name[97] = {}, effect[97] = {};
};
struct Panel {
    dial::Presets rows;
    int index = -1;
    std::string title, previous, next;
    Choice choice;
    dial::Rgb preview[8] = {};
    int colours = 0;
    int limit = 0, step = 1;
    std::string display;
    bool pending = false, mixed = false;
    bool palettePresets = false;
    void select(int i);
};
JsonObjectConst segment(JsonVariantConst state, int id);
int find(JsonVariantConst list, const char *name);
bool catalogue(Panel &p, JsonVariantConst list, JsonObjectConst seg, bool palette,
               const std::string &favourites, const std::string &hidden);
void preview(Panel &p, JsonVariantConst data);
void customPalettes(Panel &p, const Data &data, JsonObjectConst seg, const config::Settings &settings);
bool matches(JsonVariantConst state,const std::string &expected);
std::vector<std::pair<std::string,std::string>> controls(JsonObjectConst seg, JsonVariantConst meta);
bool edit(const Choice &choice, JsonObjectConst live, std::string &send, std::string &undo);
int saturation(dial::Rgb c);
}
