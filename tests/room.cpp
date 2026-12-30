#include "room.h"
#include "wled.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace dial;

namespace {
config::Settings fixture() {
    config::Settings s;
    s.pages = {{0}, {1, "desk.local"}, {9, "", "Pair"}, {4, "192.0.2.4", "Shelf"},
               {10, "", "Other"}, {2, "panel.lan"}, {8, "unused.lan"}};
    s.pages[2].members = 1 | 8 | 128;
    s.pages[4].members = 2 | 8;
    s.pages[5].all = false;
    s.pages[6].enabled = false;
    return s;
}

Light sample(int id) {
    Light l;
    l.on = true;
    l.brightness = id * 40;
    l.segment = id + 3;
    l.white = id;
    l.rgb = wheel(id * 10);
    l.effect = 27;
    l.palette = 3;
    return l;
}

// Other than explicit edits only GETs are legal, including during navigation.
void sync(Room &room, uint32_t now) {
    for (int i = 0; i < 40; ++i) {
        const Job job = room.next(now);
        if (!job.id) return;
        assert(job.id != 8);
        assert(job.request.kind == Kind::Read || job.request.kind == Kind::Info ||
               job.request.kind == Kind::List);
        Presets presets{{job.id, "Local"}};
        room.finish(job, now, true, job.id, sample(job.id), "From WLED", &presets);
    }
    assert(false);
}

void navigation() {
    const auto s = fixture();
    Room r;
    r.configure(s);
    assert(r.view().pages == 6 && r.view().position == 1);
    assert(!strcmp(r.view().name, "All Lights") && r.view().total == 2);
    r.press();
    r.turn(2, 0); // no edits before sync
    auto first = r.next(1), second = r.next(1);
    assert(first.id == 1 && second.id == 4 && r.next(1).id == 2);
    r.swipe(Swipe::Right);
    assert(r.view().position == 6 && r.view().direction == -1);
    r.finish(second, 2, true, 4, sample(4));
    r.finish(first, 2, true, 1, sample(1));
    assert(r.view().link == Link::Connecting);
    r.disconnected();
    sync(r, 10);
    assert(r.view().light.brightness == 80 && !strcmp(r.view().name, "From WLED"));
    r.swipe(Swipe::Left);
    assert(r.view().position == 1 && r.view().direction == 1);
    assert(r.view().mixedBrightness && r.view().mixedColour && r.view().light.brightness == 100);
    r.swipe(Swipe::Up);
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Hue && r.view().device == &r.device(1));
    r.swipe(Swipe::Up);
    assert(r.view().mode == Mode::Presets && r.view().device->presets()[0].id == 1);
    r.turn(1, 20);
    r.swipe(Swipe::Left);
    assert(!strcmp(r.view().name, "Pair") && r.view().total == 2 && r.view().mode == Mode::Brightness);
    r.swipe(Swipe::Left);
    assert(!strcmp(r.view().name, "Shelf") && r.view().mode == Mode::Presets);
    assert(r.view().device->presets()[0].id == 4 && !r.next(900).id);
    r.turn(1, 950);
    assert(!r.next(1399).id);
    Job recall = r.next(1400);
    assert(recall.id == 4 && recall.request.kind == Kind::Preset && recall.request.value.preset == 4);
    r.swipe(Swipe::Right);
    r.finish(recall, 1410, true, 4, {});
    r.undo(); // never route a preset undo to the group
    sync(r, 1500);
    for (int i = 0; i < 240; ++i) r.swipe(Swipe::Left);
    assert(r.view().position == 3 && !r.next(1550).id);
}

void commands() {
    const auto s = fixture();
    Room r;
    r.configure(s);
    sync(r, 1);
    r.turn(1, 50);
    r.turn(1, 51);
    r.swipe(Swipe::Right); // already queued edits keep their original targets
    r.turn(-1, 52);
    unsigned sent = 0;
    for (int i = 0; i < 3; ++i) {
        auto j = r.next(55);
        assert(j.id && j.request.kind == Kind::Brightness && j.address == unsigned(j.id));
        assert(!(sent & (1U << j.id)));
        sent |= 1U << j.id;
        // All Lights: both members go from a displayed 39% average to 49%.
        // The excluded device's own page goes from 31% to 26%.
        assert(j.request.value.brightness == (j.id == 2 ? 66 : 125));
        char patch[128];
        assert(wled::patch(j.request, patch, sizeof(patch)) && !strstr(patch, "fx") && !strstr(patch, "seg"));
        r.finish(j, 60, true, j.id, {});
    }
    assert(sent == 22 && !r.next(61).id);
    sync(r, 150);
    r.swipe(Swipe::Right);
    assert(!strcmp(r.view().name, "Other"));
    r.swipe(Swipe::Up);
    r.turn(1, 240);
    auto a = r.next(245), b = r.next(245);
    assert(a.id + b.id == 6 && a.id != b.id && !r.next(245).id);
    for (const auto &j : {a, b}) {
        assert(j.request.kind == Kind::Colour && j.request.value.segment == j.id + 3);
        assert(j.request.value.white == j.id && hueOf(j.request.value.rgb) == 25);
        r.finish(j, 250, true, j.id, {});
    }
    sync(r, 350);
    r.press();
    a = r.next(360);
    b = r.next(360);
    assert(a.id + b.id == 6 && a.id != b.id && !r.next(360).id);
    assert(a.request.kind == Kind::Power && !a.request.value.on && !b.request.value.on);
    r.finish(a, 365, false, 0, {});
    r.finish(b, 365, true, b.id, {});
    assert(r.view().online == 2); // a missing acknowledgement alone is inconclusive
    auto refresh = r.next(450);
    assert(refresh.id == b.id && refresh.request.kind == Kind::Read);
    Light off = sample(b.id);
    off.on = false;
    r.finish(refresh, 455, true, b.id, off);
    auto check = r.next(465);
    assert(check.id == a.id && check.request.kind == Kind::Read);
    r.finish(check, 470, false, 0, {});
    assert(r.view().online == 1 && r.view().total == 2);
    r.undo();
    auto undo = r.next(475);
    assert(undo.id == b.id && undo.request.kind == Kind::Power && undo.request.value.on);
    r.finish(undo, 480, true, b.id, {});
    sync(r, 2500);
    assert(r.view().online == 2 && !r.next(2501).id);
}

void firstReadRetry() {
    config::Settings s;
    s.pages = {{0}, {1, "one.local"}, {2, "two.local"}};
    Room r;
    r.configure(s);
    auto a = r.next(1), b = r.next(1);
    r.finish(a, 5, true, a.id, sample(a.id));
    assert(r.view().online == 1 && r.view().connecting);
    r.finish(b, 10, false, 0, {});
    assert(r.view().online == 1 && r.view().connecting && !r.address(b.id));
    const auto retry = r.next(110);
    assert(retry.id == b.id && retry.request.kind == Kind::Read && !retry.address);
    r.finish(retry, 120, true, b.id, sample(b.id));
    assert(r.view().online == 2 && !r.view().connecting);
    sync(r, 121);
    assert(!r.next(500).id);

    Room unreachable;
    unreachable.configure(s);
    const auto good = unreachable.next(1), bad = unreachable.next(1);
    unreachable.finish(good, 5, true, good.id, sample(good.id));
    unreachable.finish(bad, 10, false, 0, {});
    const auto second = unreachable.next(110);
    assert(second.id == bad.id && second.request.kind == Kind::Read);
    unreachable.finish(second, 120, false, 0, {});
    assert(unreachable.view().online == 1 && !unreachable.view().connecting);
    assert(unreachable.device(bad.id).link() == Link::Stale);
    sync(unreachable, 2120);
    assert(unreachable.view().online == 2);
}

void turnDuringWake() {
    config::Settings s;
    s.pages = {{0}, {1, "one.local"}};
    Room r;
    r.configure(s);
    auto off = sample(1);
    off.on = false;
    off.brightness = 51;
    const auto first = r.next(1);
    r.finish(first, 2, true, 1, off);
    r.turn(-1, 10);
    const auto wake = r.next(10);
    assert(wake.request.setPower && wake.request.value.on && wake.request.value.brightness == 51);
    r.turn(1, 20);
    r.finish(wake, 30, false, 0, {});
    const auto check = r.next(130);
    assert(check.request.kind == Kind::Read);
    r.finish(check, 135, true, check.address, off); // wake did not reach WLED
    const auto latest = r.next(136);
    assert(latest.request.kind == Kind::Brightness && latest.request.setPower);
    assert(latest.request.value.on && latest.request.value.brightness == 64);
}

void missedBrightnessReply() {
    config::Settings s;
    s.pages = {{0}, {1, "one.local"}, {2, "two.local"}};
    Room r;
    r.configure(s);
    sync(r, 1);
    r.turn(1, 10);
    auto a = r.next(10), b = r.next(10);
    assert(a.request.kind == Kind::Brightness && b.request.kind == Kind::Brightness);
    r.finish(a, 20, false, 0, {});
    r.finish(b, 21, true, b.address, {});
    assert(r.view().online == 2 && r.address(a.id) == a.address);
    auto normal = r.next(100);
    assert(normal.id == b.id && normal.request.kind == Kind::Read);
    r.finish(normal, 105, true, normal.address, b.request.value);
    const auto check = r.next(120);
    assert(check.id == a.id && check.request.kind == Kind::Read);
    r.finish(check, 140, true, check.address, sample(a.id));
    assert(r.view().online == 2 && r.view().mixedBrightness);
    assert(r.view().unconfirmed == 1);
    assert(!r.next(500).id); // use the observed state, never blindly repeat an edit
    sync(r, 4139);
    assert(r.view().unconfirmed == 1);
    sync(r, 4140);
    assert(!r.view().unconfirmed);
}

void allLightsPower() {
    auto s = fixture();
    // The All Lights action follows its ID, even when it is not the first page.
    std::swap(s.pages[0], s.pages[1]);
    Room r;
    r.configure(s);
    r.swipe(Swipe::Left);
    for (int n = 0; n < 3; ++n) {
        const auto job = r.next(1);
        assert(job.request.kind == Kind::Read);
        auto l = sample(job.id);
        l.on = job.id != 4;
        r.finish(job, 2, true, job.id, l);
    }
    sync(r, 3);
    assert(r.view().mixedPower && r.view().onCount == 1);
    r.press();
    assert(!r.view().light.on && !r.view().mixedPower);
    const auto a = r.next(10), b = r.next(10);
    assert(a.id + b.id == 5 && a.id != b.id && !r.next(10).id);
    for (const auto &job : {a, b}) {
        assert(job.request.kind == Kind::Power && !job.request.value.on);
        char body[128];
        assert(wled::patch(job.request, body, sizeof(body)));
        assert(!strcmp(body, R"({"on":false,"tt":0,"v":true,"udpn":{"nn":true}})"));
    }
    // A second press before either acknowledgement must reverse the entire group.
    r.press();
    assert(r.view().onCount == 2 && !r.view().mixedPower);
    r.finish(b, 20, true, b.id, {});
    r.finish(a, 30, true, a.id, {});
    const auto c = r.next(90), d = r.next(90);
    assert(c.id + d.id == 5 && c.id != d.id && !r.next(90).id);
    for (const auto &job : {c, d}) {
        assert(job.request.kind == Kind::Power && job.request.value.on);
        char body[128];
        assert(wled::patch(job.request, body, sizeof(body)));
        assert(!strcmp(body, R"({"on":true,"tt":0,"v":true,"udpn":{"nn":true}})"));
        r.finish(job, 95, true, job.id, {});
    }
    sync(r, 180);
    assert(!r.next(181).id && r.device(2).light().on); // excluded, no extra writes
}

void missedReadDuringPower() {
    config::Settings s;
    s.pages = {{0}, {1, "one.local"}, {2, "two.local"}};
    Room r;
    r.configure(s);
    sync(r, 1);
    const auto poll = r.next(2001);
    assert(poll.request.kind == Kind::Read);
    r.finish(poll, 2003, false, 0, {}); // connection refused on one status read
    r.press();
    assert(r.view().online == 2 && !r.view().onCount);
    const auto fast = r.next(2005);
    assert(fast.id != poll.id && fast.request.immediate && !fast.request.value.on);
    auto off = sample(fast.id);
    off.on = false;
    r.finish(fast, 2010, true, fast.address, off);
    assert(r.next(2102).id == 0);
    const auto check = r.next(2103);
    assert(check.id == poll.id && check.request.kind == Kind::Read && check.address == poll.address);
    r.press();
    r.press(); // replace the pending on with the final off
    r.finish(check, 2110, true, check.address, sample(check.id));
    assert(!r.view().onCount);
    const auto a = r.next(2111), b = r.next(2111);
    assert(a.id + b.id == 3 && a.id != b.id);
    for (const auto &j : {a,b}) {
        assert(j.request.immediate && !j.request.value.on);
        r.finish(j, 2160, true, j.address, off);
    }
    assert(!r.next(2300).id && !r.view().onCount);
}

void outagesAndAliases() {
    config::Settings s;
    s.pages = {{0}, {1, "one.local"}, {2, "two.local"}};
    Room r;
    r.configure(s);
    const auto a = r.next(10), b = r.next(10);
    r.finish(a, 20, true, 42, sample(1));
    r.finish(b, 20, true, 42, sample(2));
    assert(r.view().online == 1 && r.duplicate(2));
    r.press();
    const auto write = r.next(25);
    assert(write.id == 1 && write.address == 42 && write.request.kind == Kind::Power);
    assert(!r.next(25).id);
    r.disconnected();
    r.press();
    r.turn(1, 26);
    auto read = r.next(27);
    r.finish(write, 28, true, 42, {});
    assert(!r.anyOnline() && read.request.kind == Kind::Read);
    auto l = sample(read.id);
    l.segment = -1;
    r.finish(read, 30, true, read.id, l);
    sync(r, 31);
    r.swipe(Swipe::Up);
    r.swipe(read.id == 1 ? Swipe::Left : Swipe::Right);
    assert(r.view().mode == Mode::Brightness); // unsupported hue on this device
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Hue);
    assert(!r.next(500).id);
    auto lookup = r.next(65000);
    assert(lookup.request.kind == Kind::Read && !lookup.address);
    r.press();
    r.finish(lookup, 65001, true, 71, sample(lookup.id));
    assert(r.device(lookup.id).light().on); // no old edit crosses the DNS change
    r.disconnected();
    sync(r, 66000);
}

void single() {
    auto s = fixture();
    s.pages[1].enabled = s.pages[5].enabled = false;
    Room r;
    r.configure(s);
    sync(r, 1);
    r.swipe(Swipe::Down);
    r.swipe(Swipe::Left);
    assert(r.view().pages == 1 && !r.view().direction && r.view().mode == Mode::Presets);
    assert(r.view().device == &r.device(4));
    s.pages[3].enabled = false;
    Room empty;
    empty.configure(s);
    assert(!empty.configured() && empty.view().link == Link::Preview && !empty.next(0).id);
}

void capacity() {
    config::Settings s;
    for (int i = 1; i <= 8; ++i) {
        s.pages.emplace_back(i, "lamp" + std::to_string(i) + ".local");
        s.pages.emplace_back(8 + i, "", "Group " + std::to_string(i));
        s.pages.back().members = 255;
    }
    Room r;
    r.configure(s);
    assert(r.view().pages == 17 && r.view().total == 8);
    for (int i = 0; i < 8; ++i) {
        auto j = r.next(0);
        assert(j.id == i + 1 && j.request.kind == Kind::Read);
        auto l = sample(1);
        l.on = j.id % 2 == 1;
        r.finish(j, 1, true, j.id, l);
    }
    r.swipe(Swipe::Right);
    assert(r.view().mixedPower && r.view().position == 17 && r.view().online == 8);
    r.press();
    unsigned sent = 0;
    for (int i = 0; i < 4; ++i) {
        const auto j = r.next(10);
        assert(j.request.kind == Kind::Power && j.request.value.on && j.id % 2 == 0);
        sent |= 1U << (j.id - 1);
        r.finish(j, 11, true, j.id, {});
    }
    assert(sent == 170 && !r.view().mixedPower);
    assert(r.next(15).request.kind == Kind::Info);
}
}

void allLightsTab() {
    auto s = fixture();
    Room r;
    r.configure(s);
    sync(r, 1);
    r.swipe(Swipe::Down);
    assert(r.view().mode == Mode::Hue); // no local copies yet
    r.swipe(Swipe::Up);
    r.setLibrary(7, {{1, "Dawn"}, {2, "Day"}, {3, "Dusk"}, {4, "Night"}});
    r.swipe(Swipe::Down);
    assert(r.view().mode == Mode::Presets && !r.view().device && r.view().local);
    assert(r.view().local->entries.size() == 4 && r.view().local->selected() == -1);
    assert(!r.next(500).id);
    r.turn(-1, 510);
    assert(r.view().local->selected() == 3);
    r.turn(1, 560);
    assert(r.view().local->selected() == 0);
    r.undo();
    assert(r.view().local->selected() == -1 && !r.next(1100).id);
    r.turn(2, 1110);
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Presets && r.view().device->presets().size() == 1);
    sync(r, 1600); // the newly selected page can refresh, never recall
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Brightness && !r.view().local); // custom group
    r.swipe(Swipe::Right);
    r.swipe(Swipe::Right);
    r.turn(3, 1610);
    r.swipe(Swipe::Up);
    assert(r.view().mode == Mode::Brightness);
    r.swipe(Swipe::Up);
    r.swipe(Swipe::Up);
    assert(r.view().mode == Mode::Presets && r.view().local->selected() == -1);
    r.turn(1, 1630);
    r.setLibrary(8, {{1, "Changed"}});
    assert(r.view().local->selected() == -1);
    sync(r, 2110); // editing via the web must not recall a replacement
    r.setLibrary(9, {});
    assert(r.view().mode == Mode::Brightness);
}

void localRecall() {
    auto s = fixture();
    s.reverse = true;
    s.presetDelay = 600;
    Room r;
    r.configure(s);
    sync(r, 1);
    r.setLibrary(12, {{1,"One"}, {2,"Two"}, {3,"Three"}, {4,"Four"}});
    r.swipe(Swipe::Down);
    r.turn(1, 10);
    r.turn(2, 220);
    assert(r.view().local->selected() == 1 && !r.next(819).id);
    const auto a = r.next(820), b = r.next(820);
    assert(a.id + b.id == 5 && a.id != b.id && !r.next(820).id); // excluded member untouched
    for (const auto &j : {a, b}) {
        assert(j.request.kind == Kind::LocalPreset && j.revision == 12 && j.request.value.preset == 2);
        char out[128];
        assert(!wled::patch(j.request, out, sizeof(out))); // never a numbered WLED recall
    }
    assert(r.view().local->applying);
    r.turn(-1, 825);
    assert(r.view().local->selected() == 2); // browse while replies are outstanding
    r.undo();
    assert(r.view().local->selected() == 1 && r.view().local->applying);
    r.finish(b, 840, false, b.address, {}); // incompatible destination
    r.finish(a, 860, true, a.address, {});
    assert(!r.view().local->applying && r.view().local->skipped == 1 && r.view().online == 2);
    sync(r, 920);
    r.undo();
    const auto undo = r.next(930);
    assert(undo.id == a.id && undo.request.kind == Kind::Restore && !r.next(930).id);
    r.finish(undo, 950, true, a.address, {});
    sync(r, 1100);
    r.turn(-1, 1110);
    r.press();
    assert(r.view().local->pending < 0);
    for (int i = 0; i < 2; ++i) {
        auto j = r.next(1111);
        assert(j.request.kind == Kind::Power && j.request.immediate);
        r.finish(j, 1120, true, j.id, j.request.value);
    }
    assert(!r.next(1800).id);
    r.turn(2, 1810);
    r.disconnected();
    sync(r, 3000);
    assert(!r.next(3001).id && r.view().local->selected() == -1);
}

void localDuringPoll() {
    config::Settings s;
    s.pages = {{0}, {1,"a.local"}, {2,"b.local"}};
    for (bool stale : {false, true}) {
        Room r;
        r.configure(s);
        r.setLibrary(3, {{1,"One"}});
        sync(r, 1);
        r.swipe(Swipe::Down);
        const auto a = r.next(2001), b = r.next(2001);
        r.turn(1, 2005);
        r.finish(a, 2010, true, a.address, sample(a.id));
        assert(!r.next(2455).id);
        if (stale) {
            // A stalled member is skipped. Its late reply cannot replay the preset.
            auto fast = r.next(4455);
            assert(fast.id == a.id && fast.request.kind == Kind::LocalPreset);
            r.finish(fast, 4460, true, a.address, {});
            r.finish(b, 4470, true, b.address, sample(b.id));
            sync(r, 4600);
            assert(r.view().local->skipped == 1 && !r.next(4700).id);
        } else {
            r.finish(b, 2460, true, b.address, sample(b.id));
            auto one = r.next(2461), two = r.next(2461);
            assert(one.request.kind == Kind::LocalPreset && two.request.kind == Kind::LocalPreset);
            assert(one.id != two.id);
            r.setLibrary(4, {{1,"Replacement"}});
            assert(one.revision == 3 && two.revision == 3);
            r.finish(one, 2480, false, one.address, {});
            r.finish(two, 2480, false, two.address, {});
            sync(r, 2600);
            assert(!r.view().local->applying && r.view().local->selected() == -1);
            assert(!r.next(2700).id);
        }
    }
}

void wakeAndRefresh() {
    auto s = fixture();
    std::swap(s.pages[0], s.pages[1]);
    Room r;
    r.configure(s);
    sync(r, 1);
    r.swipe(Swipe::Down);
    r.turn(1, 10);
    r.wake();
    assert(r.view().position == 2 && r.view().mode == Mode::Brightness);
    r.turn(2, 11);
    r.press();
    r.undo();
    assert(r.view().link == Link::Connecting);
    auto a = r.next(12), b = r.next(12);
    assert(a.request.kind == Kind::Read && b.request.kind == Kind::Read && a.id+b.id == 5);
    r.wake(); // both polls predate this wake
    r.finish(a, 15, true, a.id, sample(a.id));
    r.finish(b, 15, true, b.id, sample(b.id));
    assert(!r.view().online);
    sync(r, 20);
    assert(r.view().online == 2 && !r.next(999).id);
    r.swipe(Swipe::Right);
    auto selected = r.next(1100);
    assert(selected.id == 1 && selected.request.kind == Kind::Read);
    auto changed = sample(1);
    changed.brightness = 217;
    r.finish(selected, 1110, true, 1, changed);
    assert(r.view().light.brightness == 217 && r.device(4).light().brightness == 160);
    assert(!r.next(1111).id);
    r.disconnected();
    const auto stale = r.next(1200);
    r.disconnected();
    sync(r, 1210);
    r.finish(stale, 1220, true, stale.id, changed);
    assert(r.view().light.brightness == 40);
    for (int id : {0, 4, 9, 8}) {
        s.wakePage = id;
        s.wakeMode = 2;
        Room target;
        target.configure(s);
        target.setLibrary(1, {{1, "Sunset"}});
        sync(target, 1);
        target.wake();
        sync(target, 5);
        assert(target.view().position == (id == 4 ? 4 : id == 9 ? 3 : 2));
        assert(target.view().mode == (id == 9 ? Mode::Brightness : Mode::Presets));
        assert(!target.next(900).id);
    }
}

void singleWake() {
    config::Settings s;
    s.pages.emplace_back(1, "one.local");
    s.wakeMode = 1;
    Room room;
    room.configure(s);
    sync(room, 1);
    room.wake();
    auto read = room.next(2);
    assert(read.id == 1 && read.request.kind == Kind::Read);
    room.press();
    room.turn(2, 5);
    auto plain = sample(1);
    plain.segment = -1;
    room.finish(read, 10, true, 1, plain);
    assert(room.view().mode == Mode::Brightness && !room.next(20).id);
    room.turn(1, 400);
    auto edit = room.next(400);
    assert(edit.request.kind == Kind::Brightness);
    room.finish(edit, 410, false, 0, {});
    auto check = room.next(510);
    assert(check.request.kind == Kind::Read);
    room.finish(check, 520, true, 1, edit.request.value);
    assert(!room.view().unconfirmed && !room.next(530).id);
    room.wake();
    sync(room, 600);
    assert(room.view().mode == Mode::Hue);
}

void longRun() {
    config::Settings s;
    for (int i=1; i<=8; ++i) s.pages.emplace_back(i, "test"+std::to_string(i)+".local");
    Room r;
    r.configure(s);
    const uint32_t start = 0xffff0000U;
    unsigned reads[8] = {};
    for (unsigned tick=0; tick<90000; ++tick) {
        uint32_t now = start + tick * 10;
        if (tick % 37 == 0) r.swipe(Swipe::Left);
        if (tick % 3000 == 0) r.wake();
        if (tick % 7001 == 0) r.disconnected();
        for (int i=0; i<40; ++i) {
            const Job j = r.next(now);
            if (!j.id) break;
            assert(i < 39);
            bool read = j.request.kind == Kind::Read;
            assert(read || j.request.kind == Kind::List || j.request.kind == Kind::Info);
            if (read) ++reads[j.id-1];
            const bool ok = j.id != 5 || tick % 5000 > 800;
            r.finish(j, now, ok, ok ? j.id : 0, sample(j.id));
        }
    }
    for (auto count : reads) assert(count > 140 && count < 950);
    assert(r.anyOnline());
    puts("PASS: 900 simulated seconds, eight controllers, wrap, rapid switching, outages and wake");
}

void temperaturePages() {
    config::Settings s;
    s.extraPages="t";
    s.pages = {{0}, {1,"rgb.local"}, {2,"white.local"}, {3,"both.local"}, {4,"off.local"}};
    s.wakePage = 2;
    s.wakeMode = int(Mode::Temperature);
    Room r;
    r.configure(s);
    for (int i = 0; i < 4; ++i) {
        const auto j = r.next(1);
        assert(j.request.kind == Kind::Read);
        auto l = sample(j.id);
        if (j.id > 1) {
            l.cctSegment = 10 + j.id;
            l.cct = j.id == 2 ? 0 : 255;
        }
        if (j.id == 2) l.segment = -1;
        if (j.id == 4) l.on = false;
        r.finish(j, 1, true, j.id, l);
    }
    for (int n = 0; n < 8; ++n) {
        auto j = r.next(3);
        assert(j.request.kind == Kind::List || j.request.kind == Kind::Info);
        Presets empty;
        r.finish(j, 3, true, j.id, {}, "Device", &empty);
    }
    assert(!r.next(4).id);
    r.swipe(Swipe::Down);
    assert(r.view().mode == Mode::Temperature && r.view().mixedTemperature && r.view().light.cct == 128);
    r.turn(1, 10);
    auto a = r.next(11), b = r.next(11);
    assert(a.id != b.id && a.id + b.id == 5 && !r.next(11).id);
    for (auto j : {a,b}) {
        assert(j.request.kind == Kind::Temperature && j.request.value.cct == 140);
        assert(j.request.value.cctSegment == 10+j.id);
        r.finish(j, 12, true, j.address, j.request.value);
    }
    assert(!r.view().mixedTemperature && !r.view().unconfirmed);
    r.undo();
    for (int i = 0; i < 2; ++i) {
        auto j = r.next(100);
        assert(j.request.kind == Kind::Temperature && j.request.value.cct == (j.id == 2 ? 0 : 255));
        r.finish(j, 105, true, j.address, j.request.value);
    }
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Brightness);
    r.swipe(Swipe::Down);
    assert(r.view().mode == Mode::Hue); // RGB, empty presets
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Brightness);
    r.swipe(Swipe::Up);
    assert(r.view().mode == Mode::Temperature); // white only
    r.swipe(Swipe::Left);
    assert(r.view().mode == Mode::Temperature);
    r.swipe(Swipe::Down);
    assert(r.view().mode == Mode::Hue && !r.next(200).id);
    r.wake();
    auto refresh = r.next(201);
    assert(refresh.id == 2 && refresh.request.kind == Kind::Read);
    r.finish(refresh, 202, true, 2, r.device(2).light());
    assert(r.view().mode == Mode::Temperature && !r.next(203).id);
    r.wake();
    refresh = r.next(204);
    auto plain = sample(2);
    plain.segment = -1;
    r.finish(refresh, 205, true, 2, plain);
    for (auto direction : {Swipe::Up, Swipe::Down}) {
        r.swipe(direction);
        assert(r.view().mode == Mode::Brightness && !r.next(210).id);
    }
}

int main() {
    temperaturePages();
    singleWake();
    wakeAndRefresh();
    longRun();
    allLightsTab();
    localRecall();
    localDuringPoll();
    turnDuringWake();
    firstReadRetry();
    missedBrightnessReply();
    missedReadDuringPower();
    allLightsPower();
    navigation();
    commands();
    outagesAndAliases();
    single();
    capacity();
    puts("PASS: room navigation, independent presets, overlapping groups, queued edits, aliases and outages");
}
