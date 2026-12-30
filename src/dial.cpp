#include "dial.h"

#include <algorithm>

namespace dial {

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

int brightnessPercent(uint8_t level) {
    return level ? std::max(1, (level * 100 + 127) / 255) : 0;
}

uint8_t stepBrightness(uint8_t level, int detents, int percentPerDetent) {
    // Step the displayed percentage first. Rounding a raw per-click delta
    // would accumulate error, especially with 1% steps.
    const int percent = brightnessPercent(level) +
                        std::max(-100, std::min(100, detents)) * percentPerDetent;
    if (percent <= 0) return 0;
    if (percent == 1) return 1;
    if (percent >= 100) return 255;
    return (percent * 255 + 50) / 100;
}

uint8_t brightnessTarget(const Light &light, int detents, int step, bool continuing) {
    if (!light.on) {
        // Consume the first detent to resume. Further downward detents in
        // the same spin that reached zero must leave the lights off.
        const bool down = (detents < 0) != (step < 0);
        if (!light.brightness || (continuing && down)) return 0;
        detents += detents < 0 ? 1 : -1;
        if (!detents) return light.brightness;
    }
    return stepBrightness(light.brightness, detents, step);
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
    return ringColour(desired, active, connection, ringPercent);
}

Rgb primaryColour(const Light &light) {
    // Approximate the separate W channel on the RGB display and ring.
    auto addWhite = [&](int channel) -> uint8_t {
        return std::min(255, channel + std::max(0, light.white));
    };
    return {addWhite(light.rgb.r), addWhite(light.rgb.g), addWhite(light.rgb.b)};
}

Rgb ringColour(const Light &desired, Mode active, Link link, int ringPercent) {
    if (active == Mode::Presets || (link != Link::Ready && link != Link::Preview) ||
        !desired.on || desired.segment < 0) return {};
    const Rgb rgb = primaryColour(desired);
    auto scale = [&](int channel) -> uint8_t {
        return (channel * desired.brightness * ringPercent + 12750) / 25500;
    };
    return {scale(rgb.r), scale(rgb.g), scale(rgb.b)};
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

int stepPreset(int index, int count, int steps, bool reverse) {
    if (count <= 0) return -1;
    if (index < 0 && (steps < 0) != reverse) index = 0;
    return (index + (steps % count) * (reverse ? -1 : 1) + count) % count;
}

bool Dial::canRecallLocal() const {
    return connection == Link::Ready && flight == Kind::Idle && !count && !needRead &&
           !awaitingState && !undoRequested && !browsing();
}

void Dial::queueLocal(int position) {
    // The room commits the selection once, after every eligible member
    // has finished earlier work. Never use the position as a WLED ps ID.
    if (!canRecallLocal() || position < 1 || position > 250) return;
    remember(Kind::LocalPreset);
    Request request;
    request.kind = Kind::LocalPreset;
    request.value.preset = position;
    pending[count++] = request;
}

int stepTemperature(int value, int steps, bool reverse) {
    const int percent = (value * 100 + 127) / 255;
    const int delta = std::max(-20, std::min(20, steps)) * (reverse ? -5 : 5);
    return (std::max(0, std::min(100, percent + delta)) * 255 + 50) / 100;
}

Mode adjacentMode(Mode mode, Swipe direction, bool hue, bool temperature, bool presets) {
    const Mode order[] = {Mode::Brightness, Mode::Hue, Mode::Temperature, Mode::Presets};
    const bool offered[] = {true, hue, temperature, presets};
    int i = 0;
    while (i < 3 && order[i] != mode) ++i;
    do i = (i + (direction == Swipe::Up ? 1 : 3)) % 4; while (!offered[i]);
    return order[i];
}

void Dial::swipe(Swipe direction) {
    if (direction != Swipe::Up && direction != Swipe::Down) return;
    // Room filters connected pages. The standalone preview keeps its demo tabs.
    setMode(adjacentMode(active, direction, true, desired.cctSegment >= 0, true));
}

void Dial::setMode(Mode mode) {
    pendingPreset = -1;
    grouping = false;
    active = mode;
}

bool Dial::editable() const {
    return connection == Link::Preview || connection == Link::Ready;
}

void Dial::press() {
    power(!desired.on);
}

bool Dial::power(bool on, bool master) {
    if (!editable() || (!master && (awaitingState || undoRequested || desired.on == on))) return false;
    // A master press explicitly sets every member, even if its last sample
    // already matched. A newer press supersedes an unsent undo.
    // Only a read already underway may refine the starting point. After
    // rapid presses, undo should restore the preceding group target.
    refreshPowerUndo = master && !count && !masterAttempts && (flight == Kind::Read || awaitingState);
    masterAttempts = 0;
    undoRequested = false;
    pendingPreset = -1;
    remember(Kind::Power);
    Light target = desired;
    target.on = on;
    return edit(Kind::Power, target, master);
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
    const int direction = reverse ? -1 : 1;
    if (active == Mode::Presets) {
        const int next = stepPreset(selected(), int(catalog.size()), steps, reverse);
        if (next < 0) return;
        pendingPreset = catalog[next].id;
        lastTurn = now;
        return;
    }
    if (active == Mode::Brightness) {
        const bool continuing = grouping && undoKind == Kind::Brightness && now - lastTurn < turnWindowMs;
        adjust(Kind::Brightness, brightnessTarget(desired, steps, direction * brightnessStep, continuing), now);
    } else if (active == Mode::Temperature) {
        adjust(Kind::Temperature, stepTemperature(desired.cct, steps, reverse), now);
    } else if (desired.segment >= 0 && (steps % 360) * hueStep % 360) {
        adjust(Kind::Colour, hueOf(desired.rgb) + (steps % 360) * direction * hueStep, now);
    }
}

bool Dial::adjust(Kind kind, int absolute, uint32_t now, bool overwrite) {
    if (!editable() || awaitingState || undoRequested) return false;
    const bool continuing = grouping && undoKind == kind && now - lastTurn < turnWindowMs;
    Light target = desired;
    if (kind == Kind::Brightness) {
        target.on = absolute > 0;
        if (target.on) target.brightness = std::min(255, absolute);
        if (target.on == desired.on && (!target.on || (!overwrite && target.brightness == desired.brightness))) {
            // At a limit the gesture continues even though this member needs
            // no write. A reversal should still undo to its original level.
            if (continuing) lastTurn = now;
            return false;
        }
    } else if (kind == Kind::Temperature && desired.on && desired.cctSegment >= 0) {
        if (absolute < 0 || absolute > 255 || (desired.cct == absolute && !overwrite)) return false;
        target.cct = absolute;
    } else if (kind == Kind::Colour && desired.on && desired.segment >= 0) {
        target.rgb = wheel(absolute);
        target.effect = target.palette = 0;
    } else {
        return false;
    }
    if (!continuing) remember(kind);
    grouping = true;
    lastTurn = now;
    return edit(kind, target);
}

bool Dial::edit(Kind kind, const Light &value, bool immediate) {
    if (connection == Link::Ready) {
        // Coalesce turns by field without moving a change in power past
        // another edit. Keep consecutive brightness turns together at zero.
        const bool powerChange = kind == Kind::Brightness && desired.on != value.on;
        unsigned slot = count;
        if (immediate && count && pending[count - 1].immediate) {
            // A slow device needs the latest master target, not an alternating
            // backlog. Preserve ordering across any other intervening edit.
            slot = count - 1;
        } else if (kind != Kind::Power) {
            for (unsigned i = count; i && pending[i - 1].kind != Kind::Power; --i) {
                if (pending[i - 1].kind == kind) {
                    slot = i - 1;
                    break;
                }
                if (powerChange || pending[i - 1].setPower) break;
            }
        }
        if (slot == sizeof(pending) / sizeof(pending[0])) return false;
        pending[slot].setPower = powerChange || (slot < count && pending[slot].setPower);
        pending[slot].kind = kind;
        pending[slot].immediate = immediate;
        pending[slot].value = value;
        if (slot == count) ++count;
    }
    desired = value;
    return true;
}

bool Dial::pendingEdit(uint32_t now) const {
    return count || undoRequested || (browsing() && now - lastTurn >= presetDelay);
}

Request Dial::next(uint32_t now, uint32_t interval) {
    Request request;
    if (connection == Link::Preview || flight != Kind::Idle) return request;
    if (pacing && now - lastWrite < 80) return request;
    pacing = false;
    // A master press can arrive during a preset or undo. Finish that
    // readback first, then dispatch the queued power target.
    if (count && !awaitingState && !(needRead && masterAttempts)) {
        request = pending[0];
        if (request.kind == Kind::LocalPreset) awaitingState = true;
        --count;
        for (unsigned i = 0; i < count; ++i) pending[i] = pending[i + 1];
    } else if (needRead) {
        request.kind = Kind::Read;
    } else if (undoRequested) {
        request.kind = (undoKind == Kind::Preset || undoKind == Kind::LocalPreset) ? Kind::Restore :
                       undoKind == Kind::Colour ? Kind::RevertColour : undoKind;
        request.value = before;
        request.setPower = undoKind == Kind::Brightness && (!before.on || !desired.on);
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
    } else if (now - lastRead >= interval) {
        request.kind = Kind::Read;
    }
    if (request.kind != Kind::Idle && request.kind != Kind::Read) {
        if (request.immediate) ++masterAttempts;
        else masterAttempts = 0;
        pacing = true;
        lastWrite = now;
    }
    flight = request.kind;
    return request;
}

void Dial::reconcile(const Light &sample) {
    awaitingState = false;
    if ((undoKind == Kind::Colour && before.segment != sample.segment) ||
        (undoKind == Kind::Temperature && before.cctSegment != sample.cctSegment)) {
        undoKind = Kind::Idle;
        undoRequested = grouping = false;
    }
    confirmed = desired = sample;
    connection = Link::Ready;
    // A refresh may have started before new user input. Overlay only those
    // edits; never send an old segment ID or replace a newly read white byte.
    unsigned kept = 0;
    for (unsigned i = 0; i < count; ++i) {
        Request &change = pending[i];
        if (change.kind == Kind::Power) {
            if (refreshPowerUndo && change.immediate && undoKind == Kind::Power)
                before.on = desired.on;
            desired.on = change.value.on;
        } else if (change.kind == Kind::Brightness) {
            // A wake may have missed the controller while the user kept
            // turning. Apply power with the newer, still unsent level.
            if (desired.on != change.value.on) change.setPower = true;
            desired.on = change.value.on;
            desired.brightness = change.value.brightness;
        } else if (change.kind == Kind::Temperature) {
            if (!desired.on || desired.cctSegment < 0 || desired.cctSegment != change.value.cctSegment) continue;
            desired.cct = change.value.cct;
        } else {
            if (!desired.on || desired.segment < 0 || desired.segment != change.value.segment) continue;
            desired.rgb = change.value.rgb;
            desired.effect = desired.palette = 0;
        }
        pending[kept] = change;
        pending[kept++].value = desired;
    }
    count = kept;
    refreshPowerUndo = false;
}

void Dial::disconnected() {
    if (connection == Link::Preview) return;
    desired = confirmed;
    connection = Link::Stale;
    count = 0;
    pendingPreset = -1;
    awaitingState = undoRequested = grouping = refreshPowerUndo = false;
    undoKind = Kind::Idle;
    flight = Kind::Idle;
    pacing = false;
    masterAttempts = 0;
    needRead = true;
}

void Dial::finish(uint32_t now, bool success, const Light &sample) {
    if (flight == Kind::Idle) return;
    if (!success && flight == Kind::LocalPreset) {
        // A capability mismatch is not a disconnect. Read the current
        // state and never undo or replay an unconfirmed local preset.
        if (undoKind == Kind::LocalPreset) {
            undoKind = Kind::Idle;
            undoRequested = false;
        }
        needRead = true;
    } else if (!success) {
        disconnected();  // uncertain write: discard the batch, retry only GET
        needRead = false;
        lastRead = now;
    } else if (flight == Kind::Read || (stateEdit(flight) && sample.brightness)) {
        // A fresh response can confirm an uncertain POST. Correct an observed
        // mismatch once, only while the same user action is still current.
        const bool correct = masterAttempts == 1 && !undoRequested && now - lastWrite < 2000 &&
                             sample.on != desired.on && std::none_of(pending, pending + count,
                                 [](const Request &r) { return r.kind == Kind::Power || r.setPower; });
        if (correct && edit(Kind::Power, desired, true)) {
            // Power must be restored before reconciling any later turns,
            // which would otherwise be discarded against an off sample.
            std::rotate(pending, pending + count - 1, pending + count);
        } else masterAttempts = 0;
        reconcile(sample);
        lastRead = now;
        needRead = false;
    } else {
        needRead = true;  // acknowledgement is not a state snapshot
        if (masterAttempts && !count) lastWrite = now; // older WLED: let the socket close
    }
    flight = Kind::Idle;
}

}  // namespace dial
