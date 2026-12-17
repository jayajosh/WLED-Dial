#pragma once

#include <stdint.h>
#include <string>
#include <vector>
#include "input.h"
#include "config.h"

namespace dial {

struct Rgb {
    uint8_t r, g, b;
};

Rgb wheel(int degrees);
int hueOf(Rgb rgb);

struct Light {
    bool on = false;
    uint8_t brightness = 0;  // zero means no sample yet, never sent to WLED
    int segment = -1;       // no editable primary colour
    Rgb rgb = {};
    int white = -1;         // RGB, not RGBW
    int preset = -1;
    int effect = -1;
    int palette = -1;
};

struct Preset {
    int id;
    std::string name;
};
using Presets = std::vector<Preset>;

enum class Mode { Brightness, Hue, Presets };
enum class Link { Preview, Connecting, Ready, Stale };
enum class Kind { Idle, Read, Info, List, Power, Brightness, Colour, Preset, Restore, RevertColour };

struct Request {
    Kind kind = Kind::Idle;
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

    void swipe(Swipe direction);
    void press();
    void turn(int detents, uint32_t now = 0);
    void undo();

    Request next(uint32_t now);
    void finish(uint32_t now, bool success, const Light &sample);
    void disconnected();

private:
    int ringPercent = 50, brightnessStep = 12, hueStep = 5;
    bool reverse = false;
    uint32_t presetDelay = 450;
    bool editable() const;
    void edit(Kind kind, const Light &value);
    void reconcile(const Light &sample);
    void remember(Kind kind);

    Presets catalog;
    const char *listStatus = "Loading...";
    int pendingPreset = -1;
    uint32_t lastTurn = 0;
    bool grouping = false;
    bool awaitingState = false;
    bool undoRequested = false;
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
    bool pacing = false;
    uint32_t lastWrite = 0;
    uint32_t lastRead = 0;
};

}  // namespace dial
