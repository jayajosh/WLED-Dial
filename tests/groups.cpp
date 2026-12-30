#include "room.h"
#include "wled.h"

#include <ArduinoJson.h>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace dial;

namespace {
// Simulate eight independent responders with different levels, effects,
// segment IDs and RGB/RGBW capabilities. Only explicit edits may be POSTs.
struct Fixture {
    config::Settings settings;
    Room room;
    Light live[8];

    Fixture() {
        for (int i = 0; i < 8; ++i) {
            settings.pages.emplace_back(i + 1, "test" + std::to_string(i) + ".local");
            auto &l = live[i];
            l.on = true;
            l.brightness = 30 + 20 * i; // mean 100
            l.segment = i * 2 + 1;
            l.rgb = wheel(30 * i);
            l.white = i % 2 ? 40 : -1;
            l.effect = 21 + i;
            l.palette = 5 + i;
        }
        settings.pages.emplace_back(9, "", "Subset");
        settings.pages.back().members = 15;
    }

    void start() {
        room.configure(settings);
        reads(1);
    }

    void reads(uint32_t now) {
        for (int n = 0; n < 30; ++n) {
            auto j = room.next(now);
            if (!j.id) return;
            assert(j.request.kind == Kind::Read || j.request.kind == Kind::Info ||
                   j.request.kind == Kind::List);
            room.finish(j, now, true, j.id, live[j.id - 1]);
        }
        assert(false);
    }

    // Dispatch a whole frame before any replies arrive. With more than two
    // requests outstanding the network workers accept user edits only.
    std::vector<Job> frame(uint32_t now, Kind kind, unsigned mask) {
        std::vector<Job> sent;
        while (mask) {
            const auto j = room.next(now, sent.size() >= 2);
            assert(j.id > 0 && j.id <= 8 && j.address == unsigned(j.id));
            const unsigned bit = 1U << (j.id - 1);
            assert((mask & bit) && j.request.kind == kind);
            mask &= ~bit;
            sent.push_back(j);
        }
        assert(!room.next(now, true).id);
        return sent;
    }

    void apply(const Job &j, uint32_t now) {
        auto &l = live[j.id - 1];
        char body[128];
        const auto n = wled::patch(j.request, body, sizeof(body));
        JsonDocument doc;
        assert(n && !deserializeJson(doc, body, n));
        assert(doc["udpn"]["nn"] == true);
        if (j.request.immediate) {
            assert(j.request.kind == Kind::Power && doc.size() == 4 && doc["v"] == true);
            assert(doc["tt"].is<int>() && doc["tt"].as<int>() == 0);
        } else if (j.request.setPower) {
            assert(j.request.kind == Kind::Brightness && doc.size() == 3 && doc["on"].is<bool>());
            l.on = doc["on"].as<bool>();
        } else assert(doc.size() == 2);
        if (j.request.kind == Kind::Power) {
            assert(doc["on"].is<bool>());
            l.on = doc["on"].as<bool>();
        } else if (j.request.kind == Kind::Brightness) {
            assert((l.on || j.request.setPower) && doc["bri"].is<uint8_t>() && doc["bri"].as<int>() > 0);
            l.brightness = doc["bri"].as<uint8_t>();
        } else {
            assert(l.on && doc["seg"].size() == 1);
            JsonObjectConst seg = doc["seg"][0];
            assert(seg["id"] == l.segment && seg.size() == 4);
            JsonArrayConst rgb = seg["col"][0];
            assert(rgb.size() == (l.white < 0 ? 3 : 4));
            if (l.white >= 0) assert(rgb[3] == l.white);
            l.rgb = {rgb[0].as<uint8_t>(), rgb[1].as<uint8_t>(), rgb[2].as<uint8_t>()};
            l.effect = seg["fx"].as<int>();
            l.palette = seg["pal"].as<int>();
        }
        room.finish(j, now, true, j.address, j.request.immediate ? l : Light{});
    }

    void action(uint32_t now, Kind kind, unsigned mask = 255) {
        const auto sent = frame(now, kind, mask);
        for (auto it = sent.rbegin(); it != sent.rend(); ++it) apply(*it, now + 1);
        reads(now + 90);
    }
};

void extendedGroupUse() {
    Fixture f;
    f.start();
    auto &room = f.room;
    // An hour at one action per simulated second. Each frame must
    // dispatch eight distinct jobs before the first response is delivered.
    for (unsigned second = 0; second < 3600; ++second) {
        const uint32_t now = second * 1000 + 100;
        if (!(second % 30)) {
            room.wake();
            f.reads(now - 50);
            assert(room.view().online == 8);
        }
        switch (second % 6) {
            case 0:
            case 1:
                room.turn(second % 6 ? -1 : 1, now);
                f.action(now, Kind::Brightness);
                assert(!room.view().mixedBrightness);
                break;
            case 2:
            case 3:
                room.press();
                f.action(now, Kind::Power);
                assert(room.view().onCount == (second % 6 == 2 ? 0 : 8));
                break;
            default:
                room.swipe(Swipe::Up);
                room.turn(second % 6 == 4 ? 1 : -1, now);
                f.action(now, Kind::Colour);
                // RGB matches while RGBW devices retain their white channel.
                for (int i = 0; i < 8; ++i) {
                    const auto &l = f.live[i];
                    assert(l.rgb.r == f.live[0].rgb.r && l.rgb.g == f.live[0].rgb.g &&
                           l.rgb.b == f.live[0].rgb.b && l.white == (i % 2 ? 40 : -1));
                }
                assert(room.view().mixedColour);
                room.swipe(Swipe::Down);
                break;
        }
        assert(!room.view().unconfirmed);
        f.reads(now + 500);
    }
    puts("PASS: 3600 simulated group actions, 28800 verified commands, eight sends per frame");
}

void simultaneous() {
    Fixture f;
    f.start();
    Room &r = f.room;
    assert(r.view().mixedBrightness && r.view().mixedColour);
    r.turn(1, 10);
    assert(!r.view().mixedBrightness && r.view().light.brightness == 112);
    const auto sent = f.frame(10, Kind::Brightness, 255);
    // Seven members can accept another change with one response delayed.
    for (size_t i = 1; i < sent.size(); ++i) f.apply(sent[i], 30);
    r.turn(-2, 80);
    const unsigned slow = 1U << (sent[0].id - 1);
    auto fast = f.frame(95, Kind::Brightness, 255 ^ slow);
    for (const auto &j : fast) f.apply(j, 100);
    f.apply(sent[0], 110);
    assert(r.view().light.brightness == 87 && !r.view().mixedBrightness);
    f.action(115, Kind::Brightness, slow);
    for (int i = 0; i < 8; ++i) {
        assert(f.live[i].brightness == 87 && f.live[i].effect == 21 + i && f.live[i].palette == 5 + i);
    }
    r.undo();
    f.action(210, Kind::Brightness);
    for (int i = 0; i < 8; ++i) assert(f.live[i].brightness == 30 + 20 * i);
    r.swipe(Swipe::Up);
    r.turn(3, 320);
    f.action(320, Kind::Colour);
    for (const auto &l : f.live) assert(hueOf(l.rgb) == 15 && !l.effect && !l.palette);
    r.undo();
    f.action(420, Kind::RevertColour);
    for (int i = 0; i < 8; ++i)
        assert(hueOf(f.live[i].rgb) == 30 * i && f.live[i].effect == 21 + i && f.live[i].palette == 5 + i);
    r.press();
    f.action(520, Kind::Power);
    assert(!r.view().light.on && !r.view().mixedBrightness);
    r.turn(1, 620);
    assert(!r.next(620).id); // hue never wakes the group
    r.swipe(Swipe::Down);
    r.turn(-1, 630);
    f.action(640, Kind::Brightness);
    assert(r.view().onCount == 8 && r.view().light.brightness == 100);
    for (const auto &l : f.live) assert(l.on && l.brightness == 100);
}

void sharedLevel() {
    for (int step : {1, 5, 10}) {
        Fixture f;
        f.settings.brightnessStep = step;
        f.settings.wakeGroup = false;
        for (int i = 0; i < 8; ++i) {
            f.live[i].brightness = i % 2 ? 204 : 51; // 80% and 20%
            f.live[i].on = i < 6;
        }
        f.start();
        assert(brightnessPercent(f.room.view().light.brightness) == 50);
        f.room.turn(1, 10);
        f.action(10, Kind::Brightness, 63);
        for (int i = 0; i < 6; ++i) {
            assert(f.live[i].brightness == (step == 1 ? 130 : step == 5 ? 140 : 153));
            assert(f.live[i].effect == 21 + i && f.live[i].palette == 5 + i);
        }
        assert(!f.room.view().mixedBrightness && f.room.view().mixedPower);
        assert(!f.live[6].on && f.live[6].brightness == 51 && !f.live[7].on && f.live[7].brightness == 204);
        f.room.undo();
        f.action(110, Kind::Brightness, 63);
        for (int i = 0; i < 8; ++i) assert(f.live[i].brightness == (i % 2 ? 204 : 51));
    }
}

void mixedWake() {
    for (bool custom : {false, true}) {
        Fixture f;
        const unsigned mask = custom ? 15 : 255;
        for (int i = 0; i < 8; ++i) {
            f.live[i].on = i % 2 == 0;
            f.live[i].brightness = i % 2 ? 204 : 51;
        }
        f.start();
        auto &r = f.room;
        if (custom) r.swipe(Swipe::Right);
        assert(r.view().mixedPower && r.view().light.brightness == 51);
        r.turn(1, 10);
        f.action(10, Kind::Brightness, mask);
        assert(!r.view().mixedPower && r.view().light.brightness == 64);
        for (int i = 0; i < 8; ++i) {
            if (mask & (1U << i)) assert(f.live[i].on && f.live[i].brightness == 64);
            assert(f.live[i].effect == 21 + i && f.live[i].palette == 5 + i);
        }
        r.undo();
        f.action(110, Kind::Brightness, mask);
        for (int i = 0; i < 8; ++i)
            assert(f.live[i].on == (i % 2 == 0) && f.live[i].brightness == (i % 2 ? 204 : 51));
    }
}

void groupZero() {
    for (bool wake : {false, true}) {
        Fixture f;
        f.settings.wakeGroup = wake;
        f.settings.reverse = true;
        for (auto &l : f.live) l.brightness = 13;
        f.start();
        auto &r = f.room;
        r.turn(1, 100);
        f.action(100, Kind::Brightness);
        for (int t = 200; t <= 900; t += 100) {
            r.turn(1, t);
            assert(!r.view().onCount && !r.next(t).id);
        }
        r.turn(1, 1350);
        f.action(1350, Kind::Brightness);
        for (const auto &l : f.live) assert(l.on && l.brightness == 13);
        r.turn(1, 1450);
        f.action(1450, Kind::Brightness);
        r.turn(-1, 1550); // immediate reversal
        f.action(1550, Kind::Brightness);
        for (const auto &l : f.live) assert(l.on && l.brightness == 13);
    }
}

void overwriteDuringRefresh() {
    Fixture f;
    for (int i = 0; i < 8; ++i) f.live[i].brightness = i % 2 ? 115 : 140; // 45% and 55%
    f.start();
    std::vector<Job> polls;
    for (int i = 0; i < 8; ++i) {
        const Job job = f.room.next(2010);
        assert(job.request.kind == Kind::Read);
        polls.push_back(job);
    }
    f.room.turn(1, 2011); // 50% -> 55%, already the cached level of four lights
    for (const auto &job : polls) {
        auto &l = f.live[job.id - 1];
        if (l.brightness == 140) l.brightness = 70;
        f.room.finish(job, 2012, true, job.id, l);
    }
    f.action(2013, Kind::Brightness);
    for (const auto &l : f.live) assert(l.brightness == 140);
}

void mixedMaster() {
    Fixture f;
    for (int i = 0; i < 8; ++i) f.live[i].on = i % 2 == 0;
    f.start();
    auto &r = f.room;
    // An earlier poll must not cancel the master command or its one-shot transition.
    const Job read = r.next(2010);
    assert(read.request.kind == Kind::Read);
    r.press();
    assert(!r.next(2011).id); // let the short poll finish so all eight can start together
    r.finish(read, 2050, true, read.id, f.live[read.id - 1]);
    auto sent = f.frame(2051, Kind::Power, 255);
    assert(!r.view().light.on && !r.view().mixedPower);
    for (const auto &job : sent) {
        assert(job.request.immediate && !job.request.value.on);
        f.apply(job, 2052);
    }
    f.reads(2100);
    for (const auto &l : f.live) assert(!l.on);
    r.undo();
    f.action(2140, Kind::Power);
    for (int i = 0; i < 8; ++i) assert(f.live[i].on == (i % 2 == 0));
    r.press();
    f.action(2240, Kind::Power);
    r.press();
    f.action(2340, Kind::Power);
    for (int i = 0; i < 8; ++i)
        assert(f.live[i].on && f.live[i].brightness == 30 + 20 * i && f.live[i].effect == 21 + i);
}

void slowPoll() {
    Fixture f;
    f.start();
    auto &r = f.room;
    const auto poll = r.next(2001);
    assert(poll.request.kind == Kind::Read);
    const unsigned slow = 1U << (poll.id - 1);
    r.press();
    assert(!r.next(2080).id);
    // At 80 ms release the other members even with the poll outstanding.
    for (const auto &j : f.frame(2081, Kind::Power, 255 ^ slow)) f.apply(j, 2100);
    r.press();
    f.action(2181, Kind::Power, 255 ^ slow);
    r.finish(poll, 2300, true, poll.address, f.live[poll.id - 1]);
    f.action(2301, Kind::Power, slow);
    for (const auto &l : f.live) assert(l.on);
}

void uncertainPower() {
    Fixture f;
    f.start();
    auto &r = f.room;
    r.press();
    // A confirmed POST needs no immediate GET. A lost reply needs a GET,
    // and a write is only justified when the new sample still disagrees.
    for (const auto &j : f.frame(10, Kind::Power, 255)) {
        if (j.id > 2) f.apply(j, 20);
        else {
            if (j.id == 1) f.live[0].on = false; // applied, but response lost
            r.finish(j, 20, false, 0, {});
        }
    }
    assert(!r.next(119).id && r.view().online == 8);
    for (int i = 0; i < 2; ++i) {
        const auto get = r.next(120);
        assert(get.request.kind == Kind::Read && (get.id == 1 || get.id == 2));
        r.finish(get, 130, true, get.address, f.live[get.id - 1]);
    }
    const auto correction = f.frame(131, Kind::Power, 2).front();
    assert(!correction.request.value.on && correction.request.immediate);
    r.finish(correction, 140, true, correction.address, f.live[1]); // still disagrees
    assert(!r.next(300).id && r.view().onCount == 1); // no retry loop
    r.press();
    f.action(310, Kind::Power);
    assert(!r.view().onCount);
    r.press();
    f.action(410, Kind::Power);
    assert(r.view().onCount == 8);
}

void slowMaster() {
    Fixture f;
    f.start();
    auto &r = f.room;
    r.press();
    const auto sent = f.frame(10, Kind::Power, 255);
    const Job slow = sent.back();
    for (const auto &j : sent) if (j.id != slow.id) f.apply(j, 30);
    const unsigned bit = 1U << (slow.id - 1);
    for (int i = 1; i <= 6; ++i) {
        r.press();
        f.action(100 * i, Kind::Power, 255 ^ bit);
        assert(r.view().onCount == (i % 2 ? 8 : 0));
    }
    f.apply(slow, 705);
    assert(!r.view().onCount);
    f.action(710, Kind::Power, bit);
    assert(!r.next(1000).id);
    for (const auto &l : f.live) assert(!l.on);
    r.undo(); // restore the previous press, including on the late responder
    f.action(1010, Kind::Power);
    for (const auto &l : f.live) assert(l.on);
}

void turnAfterMaster() {
    Fixture f;
    for (auto &l : f.live) l.on = false;
    f.start();
    auto &r = f.room;
    r.press();
    const auto sent = f.frame(10, Kind::Power, 255);
    r.turn(1, 15);
    for (const auto &j : sent) {
        if (j.id == 1) r.finish(j, 20, false, 0, {});
        else f.apply(j, 20);
    }
    for (const auto &j : f.frame(100, Kind::Brightness, 254)) f.apply(j, 101);
    auto read = r.next(120);
    assert(read.id == 1 && read.request.kind == Kind::Read);
    r.finish(read, 130, true, read.address, f.live[0]);
    const auto correction = f.frame(131, Kind::Power, 1).front();
    assert(correction.request.immediate && correction.request.value.on);
    f.apply(correction, 140);
    f.action(220, Kind::Brightness, 1);
    for (const auto &l : f.live) assert(l.on && l.brightness == 112);
}

void turnReversesMaster() {
    // The inline reply confirms the press. A subsequent explicit wake or
    // turn to zero must take precedence without a second master command.
    for (bool initiallyOn : {false, true}) {
        Fixture f;
        for (auto &l : f.live) {
            l.on = initiallyOn;
            l.brightness = 13;
        }
        f.start();
        auto &r = f.room;
        r.press();
        const auto sent = f.frame(10, Kind::Power, 255);
        r.turn(-1, 20);
        for (const auto &j : sent) f.apply(j, 30);
        assert(r.view().light.on == initiallyOn);
        f.action(100, Kind::Brightness);
        for (const auto &l : f.live) assert(l.on == initiallyOn && l.brightness == 13);
        assert(!r.next(200).id);
    }
}

void failedRecheck() {
    Fixture f;
    f.start();
    auto &r = f.room;
    r.press();
    for (const auto &j : f.frame(10, Kind::Power, 255))
        if (j.id == 1) r.finish(j, 20, false, 0, {});
        else f.apply(j, 20);
    r.press();
    for (const auto &j : f.frame(110, Kind::Power, 254)) f.apply(j, 115);
    const auto read = r.next(120);
    assert(read.id == 1 && read.request.kind == Kind::Read);
    r.finish(read, 125, true, read.address, f.live[0]);
    // A fresh action during a lost response must supersede the old target.
    assert(r.view().onCount == 8);
    f.action(210, Kind::Power, 1);
    r.press();
    for (const auto &j : f.frame(310, Kind::Power, 255))
        if (j.id == 1) r.finish(j, 320, false, 0, {});
        else f.apply(j, 320);
    const auto check = r.next(420);
    assert(check.id == 1 && check.request.kind == Kind::Read);
    r.finish(check, 430, false, 0, {});
    assert(r.view().online == 7 && !r.next(500).id);
    f.reads(2500);
    assert(r.view().online == 8 && r.view().onCount == 1 && !r.next(2600).id);
    r.press();
    const auto batch = f.frame(2700, Kind::Power, 255);
    for (const auto &j : batch) r.finish(j, 2710, false, 0, {});
    r.disconnected();
    f.reads(2720);
    assert(r.view().online == 8 && !r.next(3000).id);
}

void subset() {
    Fixture f;
    f.settings.reverse = true;
    f.settings.wakeGroup = false;
    f.live[0].brightness = 250;
    f.live[1].brightness = 10;
    f.live[1].rgb = f.live[0].rgb;
    f.live[1].white = 0; // RGB and RGBW with zero white are the same colour
    f.live[2].on = false;
    f.live[3].segment = -1;
    f.start();
    Room &r = f.room;
    r.swipe(Swipe::Right);
    auto v = r.view();
    assert(v.total == 4 && v.onCount == 3 && v.mixedPower && v.mixedBrightness && !v.mixedColour);
    assert(v.light.brightness == 117 && v.colourCount == 2);
    r.turn(-1, 20);
    f.action(20, Kind::Brightness, 11);
    assert(f.live[0].brightness == 130 && f.live[1].brightness == 130 && f.live[3].brightness == 130);
    assert(!r.view().mixedBrightness && r.view().mixedPower);
    r.turn(10, 130);
    f.action(130, Kind::Brightness, 11);
    assert(r.view().light.brightness == 1);
    r.swipe(Swipe::Up);
    r.turn(1, 250);
    f.action(250, Kind::Colour, 3);
    assert(hueOf(f.live[0].rgb) == 355 && hueOf(f.live[1].rgb) == 355);
    assert(!f.live[2].on && f.live[2].brightness == 70 && f.live[2].effect == 23);
    assert(f.live[3].effect == 24 && f.live[4].brightness == 110);
    r.press();
    f.action(350, Kind::Power, 4);
    assert(!r.view().mixedPower && r.view().onCount == 4 && r.view().mixedColour);
    r.swipe(Swipe::Left);
    r.swipe(Swipe::Left);
    r.swipe(Swipe::Down);
    r.turn(-1, 460);
    f.action(460, Kind::Brightness, 1);
    assert(f.live[0].brightness == 15 && f.live[1].brightness == 1);
}

void clippedBurst() {
    Fixture f;
    for (int i = 0; i < 8; ++i) f.live[i].brightness = 240 + 2 * i;
    f.start();
    f.room.turn(1, 10);
    f.action(10, Kind::Brightness);
    f.room.turn(1, 310);
    f.action(310, Kind::Brightness, 0); // all already at 100%
    f.room.turn(-1, 610);
    f.action(610, Kind::Brightness);
    for (const auto &l : f.live) assert(l.brightness == 242);
    f.room.undo();
    f.action(710, Kind::Brightness);
    for (int i = 0; i < 8; ++i) assert(f.live[i].brightness == 240 + 2 * i);
}
}

int main() {
    {
        Fixture f;
        f.settings.relative=true;
        f.start();
        f.room.turn(1,100);
        f.action(100,Kind::Brightness);
        for (int i=0;i<8;++i)
            assert(f.live[i].brightness==stepBrightness(30+20*i,1,5));
        f.room.undo();
        f.action(300,Kind::Brightness);
        for (int i=0;i<8;++i) assert(f.live[i].brightness==30+20*i);
    }
    extendedGroupUse();
    simultaneous();
    sharedLevel();
    mixedWake();
    groupZero();
    overwriteDuringRefresh();
    mixedMaster();
    slowPoll();
    uncertainPower();
    slowMaster();
    turnAfterMaster();
    turnReversesMaster();
    failedRecheck();
    subset();
    clippedBurst();
    puts("PASS: eight concurrent edits, delayed replies, shared brightness, RGBW, master power, effects and undo");
}
