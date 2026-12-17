#include "dial.h"
#include <cassert>
#include <cstdio>

static void wifiSettings() {
    using namespace config;
    Settings s, parsed;
    s.ssid = "Primary";
    s.password = "test-primary";
    s.bssid = "02:01:02:a3:B4:05";
    s.ip = "192.0.2.55";
    s.gateway = "192.0.2.1";
    s.apPassword = "test-setup";
    s.apChannel = 6;
    s.apMode = Always;
    s.apHidden = true;
    s.extra.emplace_back();
    s.extra[0].ssid = "Other";
    s.extra[0].password = "test-secondary";
    assert(decode(encode(s, true), Settings{}, parsed));
    assert(!parsed.dhcp() && parsed.extra[0].dhcp() && parsed.apMode == Always && parsed.apHidden);
    assert(parsed.apChannel == 6 && parsed.apPassword == s.apPassword);
    uint8_t bytes[6];
    assert(parseBssid(parsed.bssid, bytes) && bytes[3] == 163 && bytes[4] == 180);
    assert(!parseBssid("00:00:00:00:00:00", bytes) && !parseBssid("01:zz", bytes));
    const auto redacted = encode(parsed);
    assert(redacted.find("test-") == std::string::npos);
    assert(decode(redacted, s, parsed) && parsed.extra[0].password == s.extra[0].password &&
           parsed.apPassword == s.apPassword);
    for (auto ip : {"192.0.2.1", "192.0.2.0", "192.0.2.255", "192.0.3.55", "192.0.2.300"}) {
        Settings bad = s;
        bad.ip = ip;
        assert(!decode(encode(bad), s, parsed));
    }
    Settings bad = s;
    bad.mask = "255.0.255.0";
    assert(!decode(encode(bad), s, parsed));
    bad = s;
    bad.host = s.ip;
    assert(!decode(encode(bad), s, parsed));
    bad = s;
    bad.apChannel = 14;
    assert(!decode(encode(bad), s, parsed));
    bad = s;
    bad.apPassword = "short";
    assert(!decode(encode(bad,true), s, parsed));
    assert(decode(R"({"version":1,"ssid":"","password":"","host":"","name":"","reverse":false,
        "display":50,"ring":50,"timeout":0,"brightnessStep":12,"hueStep":5,"presetDelay":450})",
        Settings{}, parsed));
    assert(parsed.dhcp() && parsed.apPassword.empty() && parsed.apMode == AtBoot);
}

int main() {
    wifiSettings();
    using namespace config;
    Settings s, restored;
    s.ssid = "Synthetic network";
    s.password = "dummy-password";
    s.host = "192.0.2.11";
    s.name = "Desk";
    s.display = 70;
    s.ring = 0;
    s.reverse = true;
    s.timeout = 45;
    s.brightnessStep = 3;
    s.hueStep = 20;
    s.presetDelay = 900;
    const auto legacy = encode(s);
    auto old = legacy;
    old.erase(old.find(",\"links\":[]"), sizeof(",\"links\":[]") - 1);
    assert(decode(old, s, restored) && restored.links.empty());
    s.links = {{"192.0.2.12","Shelf"},{"192.0.2.13",""}};
    const auto backup = encode(s);
    assert(backup.find("password") == std::string::npos);
    assert(decode(encode(s, true), Settings{}, restored));
    assert(encode(restored) == backup && restored.password == s.password);
    assert(restored.links.size() == 2 && restored.links[0].name == "Shelf");
    for (const auto &host : {"192.0.2.11", "192.0.2.12", "bad/address"}) {
        Settings bad = s;
        bad.links[1].host = host;
        assert(!decode(encode(bad), s, restored));
    }
    assert(!decode(backup, Settings{}, restored)); // different network
    assert(decode(backup, s, restored) && restored.password == s.password);
    assert(decode(encode(Settings{}, true), s, restored) && restored.password.empty());
    for (const auto &bad : {"0.0.0.0", "127.0.0.1", "224.0.0.1", "192.0.2.01",
                            "192.0.2.256", "192.0.2.1/path", "http://192.0.2.1", "192.0.2."})
        assert(!validHost(bad));
    assert(!decode("{}", s, restored));
    assert(!decode("{", s, restored));
    Settings invalid = s;
    invalid.display = 0;
    assert(!decode(encode(invalid), s, restored));
    invalid = s;
    invalid.presetDelay = -1;
    assert(!decode(encode(invalid), s, restored));
    invalid = s;
    invalid.password = "short";
    assert(!decode(encode(invalid, true), s, restored));
    assert(restored.ssid.empty());

    dial::Dial d(true);
    d.configure(s);
    dial::Light sample;
    sample.on = true;
    sample.brightness = 100;
    sample.segment = 1;
    sample.rgb = dial::wheel(120);
    assert(d.next(0).kind == dial::Kind::Read);
    d.finish(1, true, sample);
    d.turn(1, 5);
    assert(d.light().brightness == 97 && d.ring().g == 0);
    d.swipe(dial::Swipe::Up);
    d.turn(1, 10);
    assert(dial::hueOf(d.light().rgb) == 100);
    dial::Dial p(true);
    p.configure(s);
    assert(p.next(0).kind == dial::Kind::Read);
    p.finish(1, true, sample);
    p.setPresets({{1,"A"},{5,"B"}});
    p.swipe(dial::Swipe::Down);
    p.turn(1, 100);
    assert(p.next(999).kind == dial::Kind::Idle);
    assert(p.next(1000).value.preset == 5);
    dial::Gesture g;
    g.sample(true, 100, 100, 0, 10);
    assert(!g.held(1509) && g.held(1510) && !g.held(1511));
    assert(g.sample(false, 0, 0, 1, 1530) == dial::Swipe::None && !g.doubleTap());
    puts("PASS: config storage, redaction, validation, custom controls and address gesture");
}
