#include <assert.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>

#include "wled.h"

using namespace dial;

namespace {

Light read(const char *json) {
    Light result;
    assert(wled::parseState(json, strlen(json), result));
    return result;
}

Light fixture() {
    return read(R"({"on":true,"bri":100,"ps":12,"mainseg":3,"seg":[
        {"id":0,"col":[[0,0,0]]},
        {"id":3,"col":[[255,0,0,41],[0,1,2]],"fx":19,"pal":7}]})");
}

void expectPatch(const Request &request, const char *expected) {
    char body[128];
    assert(wled::patch(request, body, sizeof(body)) == strlen(expected));
    assert(!strcmp(expected, body));
    assert(!wled::patch(request, body, 5));
}

void fixtures() {
    const auto rgbOnly = read(R"({"on":true,"bri":80,"mainseg":2,"seg":[{"id":2,"lc":1,"cct":128,"col":[[1,2,3]]}]})");
    assert(rgbOnly.segment == 2 && rgbOnly.cctSegment == -1);
    const auto white = read(R"({"on":true,"bri":80,"mainseg":7,"seg":[{"id":7,"lc":6,"cct":0,"col":[[1,2,3,4]]}]})");
    assert(white.segment == -1 && white.cctSegment == 7 && white.cct == 0);
    for (auto invalid : {R"({"id":7,"lc":4,"cct":256})", R"({"id":7,"lc":4,"cct":-1})",
                         R"({"id":7,"lc":4,"cct":1,"frz":true})", R"({"id":7,"lc":4,"cct":2,"stop":0})",
                         R"({"id":7,"lc":4,"cct":2},{"id":7})", R"({"id":7,"cct":128})"}) {
        std::string state = std::string(R"({"on":true,"bri":77,"mainseg":7,"seg":[)") + invalid + "]}";
        assert(read(state.c_str()).cctSegment < 0);
    }
    const char rgbcct[] = R"({"on":true,"bri":90,"mainseg":5,"seg":[{"id":5,"lc":7,"cct":128,"fx":9,"pal":8,"col":[[4,5,6,7]]}]})";
    Light tunable;
    std::string saved;
    assert(wled::parseState(rgbcct, sizeof(rgbcct)-1, tunable, &saved));
    assert(tunable.cctSegment == 5 && tunable.segment == 5 && saved.find("\"lc\"") == std::string::npos);
    Dial temp(true);
    assert(temp.next(0).kind == Kind::Read);
    temp.finish(1, true, tunable);
    temp.setMode(Mode::Temperature);
    temp.turn(1, 10);
    temp.turn(2, 15);
    auto cmd = temp.next(20);
    assert(cmd.kind == Kind::Temperature && cmd.value.palette == 8 && cmd.value.effect == 9);
    expectPatch(cmd, R"({"seg":[{"id":5,"cct":166}],"udpn":{"nn":true}})");
    temp.finish(25, true, {});
    assert(temp.next(100).kind == Kind::Read);
    temp.finish(105, true, cmd.value);
    temp.undo();
    expectPatch(temp.next(110), R"({"seg":[{"id":5,"cct":128}],"udpn":{"nn":true}})");
    temp.finish(115, true, {});
    assert(temp.next(200).kind == Kind::Read);
    temp.finish(210, true, tunable);
    assert(temp.next(2210).kind == Kind::Read);
    temp.turn(1, 2211);
    temp.finish(2220, true, rgbOnly);
    temp.undo();
    assert(temp.next(2230).kind == Kind::Idle);
    assert(stepTemperature(0, -2, false) == 0 && stepTemperature(255, -2, true) == 255);
    assert(stepTemperature(128, 1, true) == 115);
    wled::DeviceName name;
    const char info[] = R"({"name":"Test Dial","leds":{"count":90}})";
    assert(wled::parseName(info, sizeof(info) - 1, name));
    for (const char *bad : {"{}", R"({"name":5})", R"({"name":"  "})",
                            R"({"name":"Line\nBreak"})", R"({"name":"bad"}extra)"}) {
        assert(!wled::parseName(bad, strlen(bad), name));
        assert(!strcmp(name.text, "Test Dial"));
    }
    Request metadata;
    metadata.kind = Kind::Info;
    char body[128];
    assert(!wled::patch(metadata, body, sizeof(body)));
    Light state = fixture();
    assert(state.segment == 3 && state.white == 41 && state.rgb.r == 255);
    for (auto bad : {"", "bad", "[]", R"({"on":false,"bri":200)",
                     R"({"on":true,"bri":10}garbage)", R"({"on":1,"bri":10})",
                     R"({"on":true,"bri":256})", R"({"on":true,"bri":0})",
                     R"({"on":false,"bri":true})", R"({"on":false})"}) {
        assert(!wled::parseState(bad, strlen(bad), state));
        assert(state.brightness == 100 && state.segment == 3);
    }
    for (auto missing : {
             R"({"on":true,"bri":5})",
             R"({"on":true,"bri":5,"seg":[{"id":0,"col":[[1,2,3]]}]})",
             R"({"on":true,"bri":5,"mainseg":0,"seg":[{"id":2,"col":[[1,2,3]]}]})",
             R"({"on":true,"bri":5,"mainseg":3,"seg":[{"id":3}]})",
             R"({"on":true,"bri":5,"mainseg":0,"seg":[{"id":0,"col":[[1,2,-1]]}]})",
             R"({"on":true,"bri":5,"mainseg":0,"seg":[{"id":0,"col":[[1,2,3,400]]}]})"}) {
        const Light sample = read(missing);
        assert(sample.segment == -1 && sample.on && sample.brightness == 5);
        Dial d(true);
        assert(d.next(0).kind == Kind::Read);
        d.finish(10, true, sample);
        d.swipe(Swipe::Up);
        d.turn(1);
        assert(d.next(50).kind == Kind::Idle);
        d.swipe(Swipe::Down);
        d.turn(1);
        assert(d.next(100).kind == Kind::Brightness);
    }
    assert(wled::acknowledged("{\"success\":true}", 16));
    assert(!wled::acknowledged("{\"success\":false}", 17));
    assert(!wled::acknowledged("{\"success\":1}", 13));
    assert(!wled::acknowledged("{}", 2));
}

void coldBootAndRefresh() {
    Dial d(true);
    d.press();
    d.turn(3);
    const Request first = d.next(0);
    char body[128];
    assert(first.kind == Kind::Read && !wled::patch(first, body, sizeof(body)));
    d.turn(-2);
    d.press();
    d.finish(50, true, read(R"({"on":false,"bri":47})"));
    assert(d.link() == Link::Ready && !d.light().on && d.light().brightness == 47);
    assert(d.next(2049).kind == Kind::Idle); // no wake on a read
    assert(d.next(2050).kind == Kind::Read);
    d.finish(2100, true, fixture());
    assert(d.light().on && d.light().brightness == 100);
    assert(d.next(3100).kind == Kind::Idle);
    assert(d.next(4100).kind == Kind::Read);
    d.turn(2);  // delayed GET should not undo this edit
    d.finish(4300, true, fixture());
    assert(d.light().brightness == 125);
    expectPatch(d.next(4301), R"({"bri":125,"udpn":{"nn":true}})");
}

void rapidInput() {
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(10, true, fixture());
    d.turn(1);
    expectPatch(d.next(11), R"({"bri":112,"udpn":{"nn":true}})");
    for (int i = 0; i < 100; ++i) d.turn(1);
    d.turn(-2);
    assert(d.next(20).kind == Kind::Idle);
    d.finish(30, true, {});
    assert(d.light().brightness == 230 && d.next(90).kind == Kind::Idle);
    d.press();
    d.press();
    d.turn(-1);
    expectPatch(d.next(91), R"({"bri":230,"udpn":{"nn":true}})");
    d.finish(100, true, {});
    expectPatch(d.next(171), R"({"on":false,"udpn":{"nn":true}})");
    d.finish(190, true, {});
    expectPatch(d.next(251), R"({"on":true,"udpn":{"nn":true}})");
    d.finish(270, true, {});
    expectPatch(d.next(331), R"({"bri":217,"udpn":{"nn":true}})");
    d.finish(350, true, {});
    assert(d.next(411).kind == Kind::Read);
    d.finish(450, true, read(R"({"on":true,"bri":217})"));
    assert(d.light().brightness == 217 && d.next(451).kind == Kind::Idle);
}

void brightnessPower() {
    for (int direction : {-1, 1}) {
        Dial d(true);
        assert(d.next(0).kind == Kind::Read);
        const auto off = read(R"({"on":false,"bri":47})");
        d.finish(1, true, off);
        assert(d.next(2001).kind == Kind::Read);
        d.turn(direction, 2002);
        assert(d.light().on && d.light().brightness == 47);
        d.finish(2010, true, off); // older read cannot cancel wake
        assert(d.light().on && d.light().brightness == 47);
        d.turn(1, 2011);
        expectPatch(d.next(2012), R"({"on":true,"bri":59,"udpn":{"nn":true}})");
        d.finish(2020, true, {});
        assert(d.next(2100).kind == Kind::Read);
        d.finish(2101, true, read(R"({"on":true,"bri":59})"));
        d.undo();
        expectPatch(d.next(2110), R"({"on":false,"bri":47,"udpn":{"nn":true}})");
    }
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(1, true, read(R"({"on":true,"bri":26})")); // 10%
    d.turn(-1, 100);
    d.turn(-1, 110);
    assert(!d.light().on && d.light().brightness == 13);
    expectPatch(d.next(120), R"({"on":false,"bri":13,"udpn":{"nn":true}})");
    d.finish(130, true, {});
    assert(d.next(210).kind == Kind::Read);
    d.finish(211, true, read(R"({"on":false,"bri":13})"));
    d.turn(-1, 220);
    assert(!d.light().on && d.next(221).kind == Kind::Idle);
    d.undo();
    expectPatch(d.next(222), R"({"on":true,"bri":26,"udpn":{"nn":true}})");

    // A brightness turn can change power, so an intervening hue edit
    // must still be applied while the strip is on.
    Dial queued(true);
    auto low = fixture();
    low.on = false;
    low.brightness = 13;
    assert(queued.next(0).kind == Kind::Read);
    queued.finish(1, true, low);
    queued.turn(1, 10);
    queued.swipe(Swipe::Up);
    queued.turn(1, 20);
    queued.swipe(Swipe::Down);
    queued.turn(-1, 30);
    expectPatch(queued.next(40), R"({"on":true,"bri":13,"udpn":{"nn":true}})");
    queued.finish(45, true, {});
    assert(queued.next(120).kind == Kind::Colour);
    queued.finish(125, true, {});
    expectPatch(queued.next(200), R"({"on":false,"bri":13,"udpn":{"nn":true}})");
}

void colour() {
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(10, true, fixture());
    d.swipe(Swipe::Up);
    d.turn(0);
    assert(d.next(15).kind == Kind::Idle);
    d.turn(-24);
    expectPatch(d.next(20), R"({"seg":[{"id":3,"fx":0,"pal":0,"col":[[0,0,255,41]]}],"udpn":{"nn":true}})");
    assert(d.light().brightness == 100);
    d.finish(30, true, {});
    assert(d.next(100).kind == Kind::Read);
    d.turn(12);
    auto changed = read(R"({"on":true,"bri":88,"mainseg":7,"seg":[{"id":7,"col":[[0,255,0]]}]})");
    d.finish(110, true, changed);
    assert(d.next(120).kind == Kind::Idle);  // earlier ID no longer valid
    d.turn(24);
    expectPatch(d.next(130), R"({"seg":[{"id":7,"fx":0,"pal":0,"col":[[0,0,255]]}],"udpn":{"nn":true}})");
}

void effectWithoutHueTurn() {
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(10, true, fixture());
    d.swipe(Swipe::Up);
    assert(d.next(2009).kind == Kind::Idle);
    assert(d.next(2010).kind == Kind::Read);
    d.finish(2020, true, fixture());
    assert(d.next(2030).kind == Kind::Idle);
    d.press();
    d.turn(1);  // ignored while off, even in hue mode
    expectPatch(d.next(2040), R"({"on":false,"udpn":{"nn":true}})");
    d.finish(2050, true, {});
    assert(d.next(2120).kind == Kind::Read);
    d.finish(2130, true, fixture());
    d.swipe(Swipe::Down);
    d.turn(-1);
    expectPatch(d.next(2140), R"({"bri":87,"udpn":{"nn":true}})");
}

void presets() {
    const char json[] = R"({"0":{},"23":{"n":"Night","seg":[{"fx":78}]},"5":{"n":"Day"},
        "2":{"on":true},"250":{"n":"Last","playlist":{}},"255":{},"x":{},"4":false})";
    Presets entries;
    assert(wled::parsePresets(json, sizeof(json)-1, entries));
    assert(entries.size() == 4 && entries[0].id == 2 && entries[0].name == "Preset 2");
    assert(entries[1].name == "Day" && entries[2].name == "Night" && entries[3].id == 250);
    assert(!wled::parsePresets("{", 1, entries));
    Dial d(true);
    d.setPresets(entries);
    assert(d.next(0).kind == Kind::Read);
    auto state = fixture();
    state.preset = 5;
    d.finish(1, true, state);
    assert(d.ring().r == 50 && d.ring().g == 8);
    d.swipe(Swipe::Down);
    assert(d.mode() == Mode::Presets && d.selected() == 1 && !d.ring().r);
    assert(d.next(10).kind == Kind::Idle);
    d.turn(-2, 20);
    assert(d.selected() == 3);
    d.turn(1, 200);
    assert(d.selected() == 0);
    d.undo(); // cancel before the delay ends
    assert(d.selected() == 1 && d.next(660).kind == Kind::Idle);
    d.turn(1, 700);
    d.turn(1, 900);
    assert(d.next(1349).kind == Kind::Idle);
    expectPatch(d.next(1350), R"({"ps":250,"udpn":{"nn":true}})");
    d.finish(1360, true, {});
    d.swipe(Swipe::Up);
    d.undo(); // wait for the preset readback before restoring
    assert(d.next(1430).kind == Kind::Read);
    state.preset = 250;
    d.finish(1440, true, state);
    assert(d.next(1450).kind == Kind::Restore);
    d.finish(1460, true, {});
    assert(d.next(1530).kind == Kind::Read);
    state.preset = 5;
    d.finish(1540, true, state);
    d.undo();
    assert(d.next(1550).kind == Kind::Idle);
    d.swipe(Swipe::Down);
    d.turn(1, 1600);
    d.setPresets({{5, "Day"}});
    assert(!d.browsing());
    d.turn(1, 1700);
    d.disconnected();
    assert(!d.browsing() && !d.ring().r && d.next(2500).kind == Kind::Read);
    d.finish(2510, true, state);
    assert(d.next(2520).kind == Kind::Idle);
    assert(wled::parsePresets("{\"0\":{}}", 8, entries) && entries.empty());
    std::string full = "{\"0\":{}";
    for (int i = 250; i; --i) full += ",\"" + std::to_string(i) + "\":{\"n\":\"Name\"}";
    full += "}";
    assert(wled::parsePresets(full.data(), full.size(), entries) && entries.size() == 250);
    assert(entries.front().id == 1 && entries.back().id == 250);
}

void masterDuringPreset() {
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(1, true, fixture());
    d.setPresets({{1, "Night"}});
    d.setMode(Mode::Presets);
    d.turn(1, 10);
    assert(d.next(460).kind == Kind::Preset);
    d.setMode(Mode::Brightness);
    assert(d.power(false, true)); // switched to All Lights before the preset replied
    d.finish(470, true, {});
    assert(d.next(540).kind == Kind::Read);
    auto after = fixture();
    after.on = false;
    d.finish(545, true, after);
    expectPatch(d.next(550), R"({"on":false,"tt":0,"v":true,"udpn":{"nn":true}})");
    d.finish(555, true, {});
    assert(d.next(630).kind == Kind::Idle); // acknowledgement only: delayed GET
    assert(d.next(635).kind == Kind::Read);
    d.finish(640, true, after);
    d.undo(); // restore the power observed after the preset
    expectPatch(d.next(650), R"({"on":false,"udpn":{"nn":true}})");
}

void masterExpiry() {
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(1, true, fixture());
    assert(d.power(false, true));
    assert(d.next(100).immediate);
    d.finish(2100, true, fixture()); // too late to correct
    assert(d.light().on && d.next(2101).kind == Kind::Idle);
    assert(d.power(false, true));
    assert(d.next(2200).immediate);
    d.finish(2250, true, read(R"({"on":false,"bri":100})"));
    assert(d.next(4250).kind == Kind::Read);
    d.finish(4260, true, fixture()); // later external change, no echo
    assert(d.light().on && d.next(4261).kind == Kind::Idle);
}

void undo() {
    const char original[] = R"({"on":true,"bri":100,"ps":5,"mainseg":3,"psave":4,"pdel":2,
        "udpn":{"send":true},"seg":[{"id":3,"fx":19,"pal":7,"col":[[255,0,0,41],[0,1,2]]}]})";
    std::string snapshot;
    Light state;
    assert(wled::parseState(original, sizeof(original)-1, state, &snapshot));
    auto restore = wled::restorePatch(snapshot, R"({"seg":[{"id":3},{"id":6}]})");
    assert(restore.find("\"psave\"") == std::string::npos && restore.find("\"pdel\"") == std::string::npos);
    assert(restore.find("\"send\"") == std::string::npos && restore.find("\"nn\":true") != std::string::npos);
    assert(restore.find("\"id\":6,\"stop\":0") != std::string::npos);
    assert(restore.find("\"pd\":5") != std::string::npos && restore.find("\"ps\":") == std::string::npos);
    assert(restore.find("[255,0,0,41],[0,1,2]") != std::string::npos);
    assert(read(restore.c_str()).effect == 19 && read(restore.c_str()).brightness == 100);
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(1, true, state);
    d.swipe(Swipe::Up);
    d.turn(12, 5);
    assert(d.next(10).kind == Kind::Colour);
    d.finish(20, true, {});
    d.turn(12, 40);
    assert(d.next(90).kind == Kind::Colour);
    d.finish(100, true, {});
    assert(d.next(170).kind == Kind::Read);
    d.finish(180, true, d.light());
    d.swipe(Swipe::Up);
    d.undo();
    expectPatch(d.next(200), R"({"seg":[{"id":3,"fx":19,"pal":7,"col":[[255,0,0,41]]}],"udpn":{"nn":true}})");
    d.finish(210, true, {});
    assert(d.next(280).kind == Kind::Read);
    d.finish(290, true, state);
    d.press();
    assert(d.next(300).kind == Kind::Power);
    d.finish(310, true, {});
    assert(d.next(380).kind == Kind::Read);
    d.finish(390, true, d.light());
    d.undo();
    expectPatch(d.next(400), R"({"on":true,"udpn":{"nn":true}})");
}

void recovery() {
    Dial d(true);
    assert(d.next(0).kind == Kind::Read);
    d.finish(10, true, fixture());
    d.press();
    assert(d.next(11).kind == Kind::Power);
    d.press();
    d.turn(1);
    d.finish(1200, false, {});  // uncertain POST
    assert(d.link() == Link::Stale && d.light().on && d.light().brightness == 100);
    d.turn(5);
    d.press();
    assert(d.next(3199).kind == Kind::Idle);
    assert(d.next(3200).kind == Kind::Read);
    d.finish(3300, false, {});
    assert(d.next(5300).kind == Kind::Read);
    d.finish(5400, true, read(R"({"on":false,"bri":17})"));
    assert(!d.light().on && d.light().brightness == 17);
    assert(d.next(5500).kind == Kind::Idle);
    d.press();
    d.disconnected();
    d.press();
    assert(d.next(5600).kind == Kind::Read);
    d.finish(5700, true, fixture());
    assert(d.next(6000).kind == Kind::Idle && d.light().brightness == 100);
}

}  // namespace

void testWled() {
    fixtures();
    coldBootAndRefresh();
    rapidInput();
    brightnessPower();
    colour();
    effectWithoutHueTurn();
    presets();
    masterDuringPreset();
    masterExpiry();
    undo();
    recovery();
    puts("PASS: WLED fixtures, cold boot, refresh races, patch ordering, RGB(W) and recovery");
}
