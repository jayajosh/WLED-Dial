#include "dial.h"

#include <algorithm>

namespace dial {

constexpr uint32_t settleMs = 450;

Rgb wheel(int degrees) {
    const int h = (degrees % 360 + 360) % 360;
    const uint8_t rise = ((h % 60) * 255 + 30) / 60;
    const uint8_t fall = 255 - rise;
    switch (h / 60) {
        case 0: return {255, rise, 0};
        case 1: return {fall, 255, 0};
        case 2: return {0, 255, rise};
        case 3: return {0, fall, 255};
        case 4: return {rise, 0, 255};
        default: return {255, 0, fall};
    }
}

int hueOf(Rgb rgb) {
    const int high = std::max({rgb.r, rgb.g, rgb.b});
    const int range = high - std::min({rgb.r, rgb.g, rgb.b});
    if (!range) return 0;
    const int scaled = high == rgb.r ? (rgb.g - rgb.b) * 60 :
                       high == rgb.g ? (rgb.b - rgb.r) * 60 + 120 * range :
                                       (rgb.r - rgb.g) * 60 + 240 * range;
    return ((scaled + 360 * range + range / 2) / range) % 360;
}

Dial::Dial(bool configured) : connection(configured ? Link::Connecting : Link::Preview) {
    if (!configured) {
        desired.on = true;
        desired.brightness = 128;
        desired.segment = 0;
        desired.rgb = wheel(210);
    }
}

Rgb Dial::ring() const {
    if (active == Mode::Presets || !editable() || !desired.on || desired.segment < 0) return {};
    // Approximate the separate W channel on the panel's five RGB pixels.
    auto scale = [&](int channel) -> uint8_t {
        const int mixed = std::min(255, channel + std::max(0, desired.white));
        return (mixed * desired.brightness * ringPercent + 12750) / 25500;
    };
    return {scale(desired.rgb.r), scale(desired.rgb.g), scale(desired.rgb.b)};
}

void Dial::setPresets(Presets list) {
    catalog = std::move(list);
    listStatus = "No presets";
    if (pendingPreset >= 0 && selected() < 0) pendingPreset = -1;
}

int Dial::selected() const {
    const int id = browsing() ? pendingPreset : desired.preset;
    for (unsigned i = 0; i < catalog.size(); ++i)
        if (catalog[i].id == id) return int(i);
    return -1;
}

void Dial::swipe(Swipe direction) {
    if (direction == Swipe::None) return;
    pendingPreset = -1;
    grouping = false;
    active = Mode((int(active) + (direction == Swipe::Up ? 1 : 2)) % 3);
}

bool Dial::editable() const {
    return connection == Link::Preview || connection == Link::Ready;
}

void Dial::press() {
    if (!editable() || awaitingState || undoRequested) return;
    pendingPreset = -1;
    remember(Kind::Power);
    Light target = desired;
    target.on = !target.on;
    edit(Kind::Power, target);
}

void Dial::remember(Kind kind) {
    before = desired;
    undoKind = kind;
    grouping = false;
}

void Dial::undo() {
    if (!editable() || undoRequested) return;
    if (browsing()) {
        pendingPreset = -1;  // no request has left the dial yet
        return;
    }
    if (undoKind == Kind::Idle) return;
    grouping = false;
    if (connection == Link::Preview) {
        desired = before;
        undoKind = Kind::Idle;
    } else {
        undoRequested = true;
    }
}

void Dial::turn(int steps, uint32_t now) {
    if (!editable() || !steps || undoRequested) return;
    if (reverse) steps = -steps;
    if (active == Mode::Presets) {
        const int n = int(catalog.size());
        if (!n) return;
        int current = selected();
        if (current < 0 && steps < 0) current = 0;
        pendingPreset = catalog[(current + steps % n + n) % n].id;
        lastTurn = now;
        return;
    }
    if (!desired.on || awaitingState) return;
    Light target = desired;
    const Kind kind = active == Mode::Brightness ? Kind::Brightness : Kind::Colour;
    if (active == Mode::Brightness) {
        const int64_t raw = desired.brightness + int64_t(steps) * brightnessStep;
        target.brightness = raw < 1 ? 1 : raw > 255 ? 255 : raw;
        if (target.brightness == desired.brightness) return;
    } else if (desired.segment >= 0 && (steps % 360) * hueStep % 360) {
        target.rgb = wheel(hueOf(desired.rgb) + (steps % 360) * hueStep);
        target.effect = target.palette = 0;
    } else {
        return;
    }
    if (!grouping || undoKind != kind || now - lastTurn >= settleMs) remember(kind);
    grouping = true;
    lastTurn = now;
    edit(kind, target);
}

void Dial::edit(Kind kind, const Light &value) {
    if (connection == Link::Ready) {
        // Coalesce turns by field, but never across a press. In particular,
        // finish a brightness change before switching off, not afterwards.
        unsigned slot = count;
        if (kind != Kind::Power) {
            for (unsigned i = count; i && pending[i - 1].kind != Kind::Power; --i) {
                if (pending[i - 1].kind == kind) {
                    slot = i - 1;
                    break;
                }
            }
        }
        if (slot == sizeof(pending) / sizeof(pending[0])) return;
        pending[slot].kind = kind;
        pending[slot].value = value;
        if (slot == count) ++count;
    }
    desired = value;
}

Request Dial::next(uint32_t now) {
    Request request;
    if (connection == Link::Preview || flight != Kind::Idle) return request;
    if (pacing && now - lastWrite < 80) return request;
    pacing = false;
    if (count) {
        request = pending[0];
        --count;
        for (unsigned i = 0; i < count; ++i) pending[i] = pending[i + 1];
    } else if (needRead) {
        request.kind = Kind::Read;
    } else if (undoRequested) {
        request.kind = undoKind == Kind::Preset ? Kind::Restore :
                       undoKind == Kind::Colour ? Kind::RevertColour : undoKind;
        request.value = before;
        undoKind = Kind::Idle;
        undoRequested = false;
        awaitingState = true;
    } else if (browsing() && now - lastTurn >= presetDelay) {
        remember(Kind::Preset);
        request.kind = Kind::Preset;
        request.value.preset = pendingPreset;
        desired.preset = pendingPreset;
        pendingPreset = -1;
        awaitingState = true;
    } else if (now - lastRead >= 2000) {
        request.kind = Kind::Read;
    }
    if (request.kind != Kind::Idle && request.kind != Kind::Read) {
        pacing = true;
        lastWrite = now;
    }
    flight = request.kind;
    return request;
}

void Dial::reconcile(const Light &sample) {
    awaitingState = false;
    if (undoKind == Kind::Colour && before.segment != sample.segment) {
        undoKind = Kind::Idle;
        undoRequested = grouping = false;
    }
    confirmed = desired = sample;
    connection = Link::Ready;
    // A refresh may have started before new user input. Overlay only those
    // edits; never send an old segment ID or replace a newly read white byte.
    unsigned kept = 0;
    for (unsigned i = 0; i < count; ++i) {
        const Request &change = pending[i];
        if (change.kind == Kind::Power) {
            desired.on = change.value.on;
        } else if (!desired.on) {
            continue;
        } else if (change.kind == Kind::Brightness) {
            desired.brightness = change.value.brightness;
        } else {
            if (desired.segment < 0 || desired.segment != change.value.segment) continue;
            desired.rgb = change.value.rgb;
            desired.effect = desired.palette = 0;
        }
        pending[kept].kind = change.kind;
        pending[kept++].value = desired;
    }
    count = kept;
}

void Dial::disconnected() {
    if (connection == Link::Preview) return;
    desired = confirmed;
    connection = Link::Stale;
    count = 0;
    pendingPreset = -1;
    awaitingState = undoRequested = grouping = false;
    undoKind = Kind::Idle;
    flight = Kind::Idle;
    pacing = false;
    needRead = true;
}

void Dial::finish(uint32_t now, bool success, const Light &sample) {
    if (flight == Kind::Idle) return;
    if (!success) {
        disconnected();  // uncertain write: discard the batch, retry only GET
        needRead = false;
        lastRead = now;
    } else if (flight == Kind::Read) {
        reconcile(sample);
        lastRead = now;
        needRead = false;
    } else {
        needRead = true;  // acknowledgement is not a state snapshot
    }
    flight = Kind::Idle;
}

}  // namespace dial
