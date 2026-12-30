#pragma once

#include <stdint.h>
#include <string>
#include <vector>
#include "input.h"
#include "config.h"

namespace dial {

constexpr uint32_t turnWindowMs = 450;

struct Rgb {
    uint8_t r, g, b;
};

Rgb wheel(int degrees);
int hueOf(Rgb rgb);
int brightnessPercent(uint8_t level);
uint8_t stepBrightness(uint8_t level, int detents, int percentPerDetent);

struct Light {
    bool on = false;
    uint8_t brightness = 0;  // last nonzero WLED level; zero means no sample yet
    int segment = -1;       // no editable primary colour
    Rgb rgb = {};
    int white = -1;         // RGB, not RGBW
    int preset = -1;
    int effect = -1;
    int palette = -1;
    int16_t cctSegment = -1, cct = -1; // independent of RGB support, 0 warm .. 255 cool
};

int stepTemperature(int value, int steps, bool reverse);
uint8_t brightnessTarget(const Light &light, int detents, int step, bool continuing);

struct Preset {
    int id;
    std::string name;
    unsigned targets;
    Preset(int n=0,std::string text="",unsigned mask=0):id(n),name(std::move(text)),targets(mask){}
};
using Presets = std::vector<Preset>;
int stepPreset(int index, int count, int steps, bool reverse);

enum class Mode { Brightness, Hue, Presets, Temperature }; // persisted wake IDs
Mode adjacentMode(Mode mode, Swipe direction, bool hue, bool temperature, bool presets);
enum class Link { Preview, Connecting, Ready, Stale };
Rgb primaryColour(const Light &light);
Rgb ringColour(const Light &light, Mode mode, Link link, int ringPercent);
enum class Kind : uint8_t { Idle, Read, Info, List, Power, Brightness, Colour, Preset, LocalPreset, Restore, RevertColour, Temperature, Metadata };

inline bool stateEdit(Kind kind) {
    return kind == Kind::Power || kind == Kind::Brightness ||
           kind == Kind::Colour || kind == Kind::RevertColour || kind == Kind::Temperature;
}

struct Request {
    Kind kind = Kind::Idle;
    bool immediate = false; // All Lights power: skip fade and request inline state
    bool setPower = false;  // brightness crossed zero or is restoring power
    Light value;
};

// Only the UI task owns this state. There is at most one unanswered request.
class Dial {
public:
    explicit Dial(bool configured);
    void configure(const config::Settings &s) {
        ringPercent = s.ring;
        brightnessStep = s.brightnessStep;
        hueStep = s.hueStep;
        reverse = s.reverse;
        presetDelay = s.presetDelay;
    }
    const Light &light() const { return desired; }
    Link link() const { return connection; }
    Mode mode() const { return active; }
    Rgb ring() const;
    void setPresets(Presets list);
    void listFailed() { if (catalog.empty()) listStatus = "Unavailable"; }
    const char *emptyMessage() const { return connection == Link::Preview ? "Offline" : listStatus; }
    const Presets &presets() const { return catalog; }
    int selected() const;
    bool browsing() const { return pendingPreset >= 0; }
    bool loading() const { return awaitingState; }
    bool canRecallLocal() const;
    void queueLocal(int position);

    void swipe(Swipe direction);
    void setMode(Mode mode);
    void press();
    bool power(bool on, bool master = false);
    bool adjust(Kind kind, int absolute, uint32_t now, bool overwrite = false);
    void turn(int detents, uint32_t now = 0);
    void undo();

    bool pendingEdit(uint32_t now) const;
    bool masterPending() const { return count && pending[0].immediate; }
    Request next(uint32_t now, uint32_t interval = 2000);
    void finish(uint32_t now, bool success, const Light &sample);
    void disconnected();

private:
    int ringPercent = 50, brightnessStep = config::defaultBrightnessStep, hueStep = 5;
    bool reverse = false;
    uint32_t presetDelay = 450;
    bool editable() const;
    bool edit(Kind kind, const Light &value, bool immediate = false);
    void reconcile(const Light &sample);
    void remember(Kind kind);

    Presets catalog;
    const char *listStatus = "Loading...";
    int pendingPreset = -1;
    uint32_t lastTurn = 0;
    bool grouping = false;
    bool awaitingState = false;
    bool undoRequested = false;
    bool refreshPowerUndo = false;
    Kind undoKind = Kind::Idle;
    Light before;

    Mode active = Mode::Brightness;
    Link connection;
    Light confirmed;
    Light desired;
    Request pending[24];
    unsigned count = 0;
    Kind flight = Kind::Idle;
    bool needRead = true;
    uint8_t masterAttempts = 0;
    bool pacing = false;
    uint32_t lastWrite = 0;
    uint32_t lastRead = 0;
};

}  // namespace dial
