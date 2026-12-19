#include "room.h"

#include <algorithm>

namespace dial {
using config::maxDevices;

void Room::configure(const config::Settings &s, bool previewOnly) {
    settings = &s;
    preview.configure(s);
    if (previewOnly) return;
    unsigned enabled = 0, all = 0;
    for (const auto &p : s.pages) {
        if (!p.device() || !p.enabled) continue;
        auto &slot = slots[p.id - 1];
        slot.config = &p;
        slot.dial.configure(s);
        enabled |= p.deviceMask();
        if (p.all) all |= p.deviceMask();
        if (!config::multiple) break;
    }
    for (const auto &p : s.pages) {
        if (!p.device() && !(enabled & (enabled - 1))) continue; // zero or one target
        const unsigned mask = enabled & (p.device() ? p.deviceMask() : p.id ? p.members : all);
        if (mask) pages.push_back({&p, mask});
    }
}

bool Room::anyOnline() const {
    for (const auto &slot : slots) if (slot.dial.link() == Link::Ready) return true;
    return false;
}

void Room::wake() {
    if (pages.empty()) return preview.setMode(settings && settings->wakeMode == 1 ? Mode::Hue : Mode::Brightness);
    enterMode(Mode::Brightness);
    index = direction = 0;
    for (int i = 0; i < int(pages.size()); ++i) {
        const int id = pages[i].config->id;
        if (!id || id == settings->wakePage) index = i;
        if (id == settings->wakePage) break;
    }
    preferred = Mode(settings->wakeMode);
    const auto &page = pages[index];
    if (preferred == Mode::Presets && !page.config->device() &&
        (page.config->id || local.entries.empty())) preferred = Mode::Brightness;
    enterMode(preferred);
    lastKind = Kind::Idle;
    undoMask = 0;
    local.cursor = -1;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(page.mask & (1U << i))) continue;
        slots[i].waking = true;
        slots[i].wakeRead = false; // a poll started before wake cannot release the input guard
    }
}

void Room::setLibrary(uint32_t revision, Presets entries) {
    libraryRevision = revision;
    local.entries = std::move(entries);
    local.cursor = local.pending = -1;
    local.skipped = local.total = 0;
    if (local.entries.empty() && !pages.empty() && !pages[index].config->id &&
        preferred == Mode::Presets) preferred = Mode::Brightness;
}

View Room::view() const {
    View v;
    if (pages.empty()) {
        v.device = &preview;
        v.link = Link::Preview;
        v.light = preview.light();
        v.mode = preview.mode();
        return v;
    }
    const auto &page = pages[index];
    const auto &p = *page.config;
    v.position = index + 1;
    v.pages = int(pages.size());
    v.direction = direction;
    for (int i = 0; i < maxDevices; ++i)
        if ((page.mask & (1U << i)) && slots[i].unconfirmed) ++v.unconfirmed;
    if (p.device()) {
        const auto &s = slots[p.id - 1];
        v.name = !p.name.empty() ? p.name.c_str() : s.name.empty() ? p.host.c_str() : s.name.c_str();
        v.device = &s.dial;
        v.link = s.waking ? Link::Connecting : s.dial.link();
        v.light = s.dial.light();
        v.mode = s.dial.mode();
        if (v.mode == Mode::Hue && v.link == Link::Ready && v.light.segment < 0)
            v.mode = Mode::Brightness;
        v.duplicate = s.duplicate;
        return v;
    }
    v.name = p.id ? p.name.c_str() : "All Lights";
    if (!p.id && !local.entries.empty()) v.local = &local;
    v.mode = preferred == Mode::Presets && !v.local ? Mode::Brightness : preferred;
    unsigned online = 0, powered = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(page.mask & (1U << i))) continue;
        const auto &d = slots[i].dial;
        ++v.total;
        v.connecting |= slots[i].waking || d.link() == Link::Connecting;
        if (slots[i].waking || d.link() != Link::Ready) continue;
        online |= 1U << i;
        ++v.online;
        if (d.light().on) {
            powered |= 1U << i;
            ++v.onCount;
        }
    }
    v.link = v.online ? Link::Ready : v.connecting ? Link::Connecting : Link::Stale;
    if (!online) return v;

    // While off, keep a shared remembered level for the first turn.
    const unsigned members = powered ? powered : online;
    int sum = 0, first = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(members & (1U << i))) continue;
        const auto &l = slots[i].dial.light();
        if (!first) first = l.brightness;
        if (powered && first != l.brightness) v.mixedBrightness = true;
        sum += l.brightness;
        if (l.segment < 0) continue;
        if (!v.colourCount) v.light = l;
        if (l.rgb.r != v.light.rgb.r || l.rgb.g != v.light.rgb.g || l.rgb.b != v.light.rgb.b ||
            std::max(0, l.white) != std::max(0, v.light.white)) v.mixedColour = true;
        v.colours[v.colourCount++] = primaryColour(l);
    }
    if (v.mode == Mode::Hue && !v.colourCount) v.mode = Mode::Brightness;
    v.mixedPower = v.onCount && v.onCount < v.online;
    v.light.on = v.onCount != 0;
    const int count = v.onCount ? v.onCount : v.online;
    v.light.brightness = (sum + count / 2) / count;
    return v;
}

void Room::enterMode(Mode mode) {
    local.pending = -1;
    const auto &page = pages[index];
    if (!page.config->device() && mode == Mode::Presets) mode = Mode::Brightness;
    for (int i = 0; i < maxDevices; ++i)
        if (page.mask & (1U << i)) slots[i].dial.setMode(mode);
}

void Room::swipe(Swipe swipe) {
    if (swipe == Swipe::None) return;
    if (pages.empty()) return preview.swipe(swipe);
    if (swipe == Swipe::Left || swipe == Swipe::Right) {
        if (pages.size() == 1) return;
        // Cancel a highlighted preset before its selection delay elapses.
        enterMode(Mode::Brightness);
        direction = swipe == Swipe::Left ? 1 : -1;
        index = (index + direction + int(pages.size())) % int(pages.size());
        for (int i = 0; i < maxDevices; ++i)
            slots[i].selected = pages[index].mask & (1U << i);
        enterMode(preferred);
    } else {
        const View current = view();
        int next = int(current.mode);
        do {
            next = (next + (swipe == Swipe::Up ? 1 : 2)) % 3;
        } while ((!current.device && !current.local && Mode(next) == Mode::Presets) ||
                 (Mode(next) == Mode::Hue && current.link == Link::Ready && current.light.segment < 0));
        preferred = Mode(next);
        enterMode(preferred);
    }
    lastKind = Kind::Idle;
}

void Room::remember(unsigned mask, Kind kind, uint32_t now) {
    const bool burst = (kind == Kind::Brightness || kind == Kind::Colour) &&
                       lastKind == kind && index == undoPage && now - lastTurn < turnWindowMs;
    if (!mask && !burst) return;
    undoMask = burst ? undoMask | mask : mask;
    undoPage = index;
    lastKind = kind;
    lastTurn = now;
}

void Room::turn(int steps, uint32_t now) {
    if (pages.empty()) return preview.turn(steps, now);
    if (!steps) return;
    const View v = view();
    const auto &page = pages[index];
    if (v.link != Link::Ready) return;
    if (v.mode == Mode::Presets) {
        if (v.device) return slots[page.config->id - 1].dial.turn(steps, now);
        if (!v.local || !v.online) return;
        local.pending = stepPreset(local.selected(), int(local.entries.size()), steps, settings->reverse);
        selectionTime = now;
        selectionMask = 0;
        for (int i = 0; i < maxDevices; ++i)
            if ((page.mask & (1U << i)) && !slots[i].waking && slots[i].dial.link() == Link::Ready)
                selectionMask |= 1U << i;
        return;
    }
    const Kind kind = v.mode == Mode::Brightness ? Kind::Brightness : Kind::Colour;
    const int direction = settings->reverse ? -1 : 1;
    const int offset = (steps % 360) * direction * settings->hueStep;
    if (kind == Kind::Colour && offset % 360 == 0) return;
    // Compute one target from the displayed value before editing any member.
    const bool continuing = lastKind == Kind::Brightness && index == undoPage && now - lastTurn < turnWindowMs;
    const int target = kind == Kind::Brightness
        ? brightnessTarget(v.light, steps, direction * settings->brightnessStep, continuing)
        : hueOf(v.light.rgb) + offset;
    // Include even a member whose cached level already matches the new
    // target. A pending poll may still report a different starting level.
    const bool overwrite = kind == Kind::Brightness && v.mixedBrightness;
    unsigned changed = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(page.mask & (1U << i)) || slots[i].waking) continue;
        if (kind == Kind::Brightness && v.mixedPower && !settings->wakeGroup && !slots[i].dial.light().on)
            continue;
        if (slots[i].dial.adjust(kind, target, now, overwrite)) changed |= 1U << i;
    }
    remember(changed, kind, now);
}

void Room::press() {
    if (pages.empty()) return preview.press();
    local.pending = -1;
    const View v = view();
    const auto &page = pages[index];
    const bool master = page.config->id == 0;
    const bool on = master ? v.onCount == 0 : !v.light.on || v.mixedPower;
    unsigned changed = 0;
    for (int i = 0; i < maxDevices; ++i)
        if ((page.mask & (1U << i)) && !slots[i].waking && slots[i].dial.power(on, master)) changed |= 1U << i;
    remember(changed, Kind::Power, 0);
}

void Room::undo() {
    if (pages.empty()) return preview.undo();
    if (local.pending >= 0) {
        local.pending = -1;
        return;
    }
    const auto &p = *pages[index].config;
    if (p.device() && slots[p.id - 1].dial.browsing()) return slots[p.id - 1].dial.undo();
    if (undoPage != index) return;
    if (lastKind == Kind::LocalPreset) local.cursor = -1;
    for (int i = 0; i < maxDevices; ++i) if (undoMask & (1U << i)) slots[i].dial.undo();
    undoMask = 0;
    lastKind = Kind::Idle;
}

void Room::settleSelection(uint32_t now) {
    if (local.pending < 0 || local.applying || now - selectionTime < unsigned(settings->presetDelay)) return;
    // Keep the destination set from the last detent. Allow older jobs to
    // drain, but never replay a selection on a late or reconnected member.
    unsigned ready = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(selectionMask & (1U << i))) continue;
        auto &s = slots[i];
        if (!s.token && !s.rechecking && s.dial.canRecallLocal()) ready |= 1U << i;
        else if (now - selectionTime < unsigned(settings->presetDelay) + 2000) return;
    }
    local.cursor = local.pending;
    local.pending = -1;
    local.applying = ready;
    local.total = __builtin_popcount(pages[index].mask);
    local.skipped = local.total - __builtin_popcount(ready);
    sendingRevision = libraryRevision;
    for (int i = 0; i < maxDevices; ++i)
        if (ready & (1U << i)) slots[i].dial.queueLocal(local.cursor + 1);
    if (ready) remember(ready, Kind::LocalPreset, now);
    else undoMask = 0;
}

Job Room::next(uint32_t now, bool editsOnly) {
    if (pages.empty()) return {};
    for (auto &s : slots)
        if (s.unconfirmed && now - s.warningAt >= 4000) s.unconfirmed = false;
    settleSelection(now);
    const unsigned selected = pages[index].mask;
    // A short poll already in progress can stagger an otherwise simultaneous
    // press. Give it up to 80 ms from its start, without holding up the UI,
    // other edits, or subsequent presses behind a long-running request.
    bool waitForPoll = false;
    for (const auto &s : slots) {
        if (s.token && s.polling && now - s.pollStarted < 80 && s.dial.masterPending()) {
            waitForPoll = true;
            break;
        }
    }
    // Drain edits first, then poll the selected page, then other devices.
    // Metadata is optional and never acknowledges a light-state request.
    for (int pass = 0; pass < (editsOnly ? 1 : 5); ++pass) {
        for (int j = 0; j < maxDevices; ++j) {
            const int i = (cursor + j) % maxDevices;
            auto &s = slots[i];
            if (!s.config || s.token) continue;
            const bool visible = selected & (1U << i);
            Job job;
            if (pass == 0 && !s.dial.pendingEdit(now)) continue;
            if (pass && visible != (pass == 1 || pass == 3)) continue;
            if (s.rechecking) {
                // Hold queued edits behind a fresh read of the same member.
                if (now - s.failedAt < 100) continue;
                job.request.kind = Kind::Read;
            } else if (pass < 3) {
                if (waitForPoll && s.dial.masterPending()) continue;
                const uint32_t interval = s.waking ? 0 : s.duplicate ? 30000 :
                    !visible ? 6000 : s.selected && s.dial.link() == Link::Ready ? 1000 : 2000;
                job.request = s.dial.next(now, interval);
                if (pass && job.request.kind == Kind::Idle) s.selected = false;
            } else if (s.dial.link() == Link::Ready && !s.dial.pendingEdit(now)) {
                if (s.needInfo || now - s.lastInfo >= 60000) job.request.kind = Kind::Info;
                else if (s.needList && !listing) job.request.kind = Kind::List;
            }
            if (job.request.kind == Kind::Idle) continue;
            if (job.request.kind == Kind::Read) {
                s.wakeRead = s.waking;
                s.selected = false;
            }
            if (stateEdit(job.request.kind)) s.expected = job.request;
            s.polling = !s.rechecking && (job.request.kind == Kind::Read ||
                        job.request.kind == Kind::Info || job.request.kind == Kind::List);
            if (s.polling) s.pollStarted = now;
            if (job.request.kind == Kind::List) listing = true;
            if (job.request.kind == Kind::Preset) remember(1U << i, Kind::Preset, now);
            if (job.request.kind == Kind::LocalPreset) job.revision = sendingRevision;
            job.id = i + 1;
            job.host = s.config->host.c_str();
            job.address = s.address;
            if (job.request.kind == Kind::Read && now - s.resolved >= 60000) job.address = 0;
            if (!++serial) ++serial;
            job.token = s.token = serial;
            cursor = (i + 1) % maxDevices;
            return job;
        }
    }
    return {};
}

static bool matches(const Request &r, const Light &l) {
    const auto &v = r.value;
    if (r.kind == Kind::Power) return l.on == v.on;
    if (r.kind == Kind::Brightness)
        return (!r.setPower || l.on == v.on) && l.brightness == v.brightness;
    return (v.effect < 0 || l.effect == v.effect) && (v.palette < 0 || l.palette == v.palette) &&
           l.segment == v.segment && l.rgb.r == v.rgb.r && l.rgb.g == v.rgb.g &&
           l.rgb.b == v.rgb.b && (v.white < 0 || l.white == v.white);
}

void Room::finish(const Job &job, uint32_t now, bool success, uint32_t address,
                  const Light &sample, const char *name, Presets *list) {
    if (job.id < 1 || job.id > maxDevices || !job.token) return;
    auto &s = slots[job.id - 1];
    if (s.token != job.token) return;
    s.token = 0;
    if (job.request.kind == Kind::Info) {
        if (success) s.name = name;
        s.lastInfo = now;
        s.needInfo = false;
        s.needList = true;
        return;
    }
    if (job.request.kind == Kind::List) {
        listing = s.needList = false;
        if (success && list) s.dial.setPresets(std::move(*list));
        else s.dial.listFailed();
        return;
    }
    if (job.request.kind == Kind::LocalPreset) {
        s.expected = {};
        local.applying &= ~s.config->deviceMask();
        if (!success && job.revision == libraryRevision) ++local.skipped;
        s.dial.finish(now, success, {});
        return;
    }
    // Check the initial connection or a previously online member once
    // more before reporting a failure. Keep the original flight open,
    // so a fresh read can confirm a missed reply without repeating a turn.
    if (!success && !s.rechecking && (s.address || s.dial.link() == Link::Connecting) &&
        (job.request.kind == Kind::Read || stateEdit(job.request.kind))) {
        s.failedAt = now;
        s.rechecking = true;
        return;
    }
    s.rechecking = false;
    if (job.request.kind == Kind::Read) {
        if (s.wakeRead) s.waking = s.wakeRead = false;
        s.duplicate = false;
        if (success && address) {
            // A DNS alias must never create a second writable copy.
            for (const auto &other : slots)
                if (&other != &s && other.address == address) s.duplicate = true;
        }
        success = success && address && !s.duplicate;
        if (success && s.lastAddress && s.lastAddress != address) {
            s.expected = {};
            s.dial.disconnected(); // discard edits made against the old address
            s.dial.next(now);
            s.needInfo = true;
            s.name.clear();
            s.dial.setPresets({});
            undoMask &= ~s.config->deviceMask();
            selectionMask &= ~s.config->deviceMask();
        }
        if (success) s.lastAddress = address;
        if (!job.address) s.resolved = now;
    }
    s.dial.finish(now, success, sample);
    if (s.expected.kind != Kind::Idle && (!success || sample.brightness)) {
        s.unconfirmed = !success || (!matches(s.expected, sample) && !s.dial.masterPending());
        s.warningAt = now;
        s.expected = {};
    } else if (job.request.kind == Kind::Preset || job.request.kind == Kind::Restore) {
        s.expected = {};
        s.unconfirmed = !success;
        s.warningAt = now;
    }
    s.address = success ? address : 0;
    if (!success) {
        s.needInfo = true;
        undoMask &= ~s.config->deviceMask();
        selectionMask &= ~s.config->deviceMask();
    }
}

void Room::disconnected() {
    for (auto &s : slots) {
        if (!s.config) continue;
        s.dial.disconnected();
        s.address = s.token = 0;
        s.needInfo = true;
        s.needList = s.duplicate = s.rechecking = false;
        s.waking = s.wakeRead = s.selected = s.unconfirmed = false;
        s.expected = {};
    }
    listing = false;
    local.pending = local.cursor = -1;
    local.applying = selectionMask = 0;
    local.total = local.skipped = 0;
    undoMask = 0;
    lastKind = Kind::Idle;
}
} // namespace dial
