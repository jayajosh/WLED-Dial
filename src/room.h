#pragma once

#include "dial.h"
#include "lighting.h"
#include <memory>

namespace dial {

// A job always belongs to a controller, never to a movable page index.
struct Job {
    int id = 0;
    const char *host = nullptr;
    uint32_t address = 0, token = 0;
    uint32_t revision = 0; // local library, only for Kind::LocalPreset
    Request request;
    lighting::Choice choice;
};

struct LocalPresets {
    Presets entries;
    int cursor = -1, pending = -1;
    unsigned applying = 0;
    int skipped = 0, total = 0;
    int selected() const { return pending >= 0 ? pending : cursor; }
};

struct View {
    const lighting::Panel *panel = nullptr;
    const Dial *device = nullptr;
    const LocalPresets *local = nullptr;
    const char *name = "";
    Light light;
    Link link = Link::Connecting;
    Mode mode = Mode::Brightness;
    int position = 0, pages = 0, direction = 0;
    int onCount = 0, online = 0, total = 0;
    int unconfirmed = 0;
    Rgb colours[config::maxDevices] = {};
    int colourCount = 0;
    bool mixedPower = false, mixedBrightness = false, mixedColour = false, mixedTemperature = false;
    bool duplicate = false, connecting = false;
};

// UI-task owner. Settings and their strings are immutable for the whole boot.
class Room {
public:
    void configure(const config::Settings &settings, bool previewOnly = false);
    void setLibrary(uint32_t revision, Presets entries);
    bool configured() const { return !pages.empty(); }
    View view() const;
    void swipe(Swipe direction);
    void turn(int steps, uint32_t now);
    void press();
    void undo();
    Job next(uint32_t now, bool editsOnly = false);
    void finish(const Job &job, uint32_t now, bool success, uint32_t address,
                const Light &sample, const char *name = "", Presets *list = nullptr,
                lighting::Data *data = nullptr);
    void disconnected();
    bool anyOnline() const;
    void wake();
    const Dial &device(int id) const { return slots[id - 1].dial; }
    const char *reportedName(int id) const { return slots[id - 1].name.c_str(); }
    bool duplicate(int id) const { return slots[id - 1].duplicate; }
    uint32_t address(int id) const { return slots[id - 1].address; }

private:
    struct Slot {
        Dial dial{true};
        std::unique_ptr<lighting::Data> data;
        lighting::Choice choice;
        int segment = -1;
        int metadata = -1;
        const config::Page *config = nullptr;
        std::string name;
        uint32_t address = 0, lastAddress = 0, resolved = 0, token = 0, lastInfo = 0;
        uint32_t pollStarted = 0, failedAt = 0;
        bool polling = false, rechecking = false;
        bool needInfo = true, needList = false, duplicate = false;
        bool selected = false, waking = false, wakeRead = false;
        Request expected;
        bool unconfirmed = false;
        uint32_t warningAt = 0;
    };
    struct Page {
        const config::Page *config;
        unsigned mask;
    };
    Slot slots[config::maxDevices];
    Dial preview{false};
    const config::Settings *settings = nullptr;
    std::vector<Page> pages;
    int index = 0, direction = 0, cursor = 0;
    Mode preferred = Mode::Brightness;
    bool awaitingPalette = false;
    LocalPresets local;
    uint32_t libraryRevision = 0, sendingRevision = 0, selectionTime = 0;
    unsigned selectionMask = 0;
    unsigned undoMask = 0;
    int undoPage = -1;
    Kind lastKind = Kind::Idle;
    uint32_t lastTurn = 0, serial = 0;
    bool listing = false;
    lighting::Panel panel;
    int source = -1;
    void browse(int delta);
    void refreshPanel();
    int targetSegment(int i) const;
    int pendingSegments[config::maxDevices]={};
    void remember(unsigned mask, Kind kind, uint32_t now);
    void enterMode(Mode mode);
    void settleSelection(uint32_t now);
};

} // namespace dial
