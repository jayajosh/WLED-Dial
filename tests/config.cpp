#include "dial.h"
#include <ArduinoJson.h>
#include <cassert>
#include <cstdio>

static void wifiSettings() {
    using namespace config;
    Settings s, parsed;
    assert(s.timeout == 30);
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
    assert(parsed.timeout == 30);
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
    bad.pages.emplace_back(1, s.ip);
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
    assert(parsed.dhcp() && parsed.apPassword.empty() && parsed.apMode == AtBoot && parsed.brightnessStep == 5);
}

static void brightnessSettings() {
    using namespace config;
    Settings s, restored;
    assert(s.brightnessStep == 5 && s.wakeGroup);
    s.ssid = "Primary";
    s.password = "test-primary";
    s.pages = {{0}, {1, "one.local"}, {2, "two.local"}, {9, "", "Both"}};
    s.pages[3].members = 3;
    JsonDocument doc;
    assert(!deserializeJson(doc, encode(s, true)));
    assert(doc["version"] == 3 && doc["relative"].isUnbound());
    auto load = [&] {
        std::string json;
        serializeJson(doc, json);
        return decode(json, Settings{}, restored);
    };
    assert(doc["wakeGroup"] == true);
    doc["groupRelative"]=true;
    doc["pages"][3]["segments"]["1"]=7;
    doc["pages"][2]["hidden"]=true;
    doc["dimAfter"]=10;
    doc["accelerate"]=true;
    assert(load() && restored.relative && restored.accelerate && restored.dimAfter==10 &&
           restored.pages[2].hidden && restored.pages[3].segments[0]==7);
    doc["pages"][3]["segments"]["1"]=256;
    assert(!load());
    assert(!deserializeJson(doc,encode(s,true)));
    doc["wakeGroup"] = false;
    assert(load() && !restored.wakeGroup);
    assert(decode(encode(restored), s, restored) && !restored.wakeGroup);
    doc["wakeGroup"] = "false";
    assert(!load());
    doc["wakeGroup"] = nullptr;
    assert(!load());
    doc.remove("wakeGroup");
    assert(load() && restored.wakeGroup);
    doc["palettePage"]=1;
    assert(load() && restored.palettePage==1);
    doc["palettePage"]=2;
    assert(!load());
    doc.remove("palettePage");
    assert(load() && restored.palettePage==0);
    assert(restored.extraPages.empty() && restored.palettePresets.empty());
    doc["extraPages"]="qxtseacg";
    doc["palettePresets"]="Ocean|Forest";
    assert(load() && restored.hasPage('q') && restored.palettePresets=="Ocean|Forest");
    assert(decode(encode(restored),s,restored) && restored.extraPages=="qxtseacg");
    doc["extraPages"]="qq";
    assert(!load());
    doc["extraPages"]="z";
    assert(!load());
    doc.remove("extraPages");
    doc.remove("palettePresets");
    for (int step = 1; step <= 10; ++step) {
        doc["brightnessStep"] = step;
        assert(load() && restored.brightnessStep == step);
    }
    for (int step : {-1, 0, 11, 64}) {
        doc["brightnessStep"] = step;
        assert(!load());
    }
    doc["brightnessStep"] = 2.5;
    assert(!load());
    doc["brightnessStep"] = "5";
    assert(!load());
    doc["version"] = 2;
    doc["brightnessStep"] = 12;
    assert(load() && restored.brightnessStep == 5); // no previous mode
    for (bool relative : {true, false}) {
        doc["relative"] = relative;
        for (int step = 1; step <= 64; ++step) {
            doc["brightnessStep"] = step;
            assert(load());
            const int pct = int(step * 100.0 / 255 + 0.5);
            s.brightnessStep = pct < 1 ? 1 : pct > 10 ? 10 : pct;
            assert(encode(restored, true) == encode(s, true));
            assert(decode(encode(restored), s, restored) && restored.brightnessStep == s.brightnessStep);
        }
    }
    doc["brightnessStep"] = 65;
    assert(!load());
    doc["brightnessStep"] = 12;
    doc["relative"] = 1;
    assert(!load());
    doc["relative"] = nullptr;
    assert(!load());
}

static void pages() {
    using namespace config;
    Settings s, restored;
    const auto legacy = R"({"version":1,"ssid":"Test","password":"synthetic","host":"192.0.2.11","name":"Desk",
        "display":40,"ring":65,"reverse":true,"brightnessStep":13,"hueStep":5,"presetDelay":900,"timeout":0)";
    assert(decode(std::string(legacy) + "}", s, restored) && restored.pages.size() == 2);
    assert(decode(std::string(legacy) + R"(,"links":[{"host":"192.0.2.12","name":""},
        {"host":"192.0.2.13","name":"Shelf"}]})", s, restored));
    assert(restored.pages.size() == 4 && restored.pages[0].id == 0 && restored.pages[1].name == "Desk");
    assert(restored.timeout == 0 && restored.password == "synthetic" && restored.ring == 65 &&
           restored.reverse && restored.brightnessStep == 5);
    for (int i = 1; i < 4; ++i)
        assert(restored.pages[i].id == i && restored.pages[i].enabled && restored.pages[i].all);
    s.pages = {{9, "", "Pair"}, {8, "Desk.LAN."}, {0}, {2, "lamp-1.local"}, {1, "192.0.2.13"}};
    s.pages[0].members = 130;
    s.pages[1].enabled = false;
    s.pages[3].all = false;
    assert(decode(encode(s), s, restored));
    assert(restored.pages[1].host == "desk.lan" && !restored.pages[1].enabled);
    assert(!restored.pages[3].all && restored.pages[0].members == 130);
    for (auto host : {"Lamp-1.local.", "0x7f000001", "localhost", "-test", "test-.lan",
                      "test:80", "test..lan", "test.local/path", "not a host", "127.0.0.1", "123"}) {
        auto bad = s;
        bad.pages[1].host = host;
        assert(!decode(encode(bad), s, restored));
    }
    for (unsigned mask : {0, 8, 256}) {
        s.pages[0].members = mask;
        assert(!decode(encode(s), s, restored));
    }
    s.pages[0].members = 130;
    s.pages.push_back({2, "lamp2.local"});
    assert(!decode(encode(s), s, restored));
    s.pages.pop_back();
    s.pages.erase(s.pages.begin() + 2);
    assert(!decode(encode(s), s, restored));
}

int main() {
    wifiSettings();
    brightnessSettings();
    pages();
    using namespace config;
    Settings s, restored;
    s.ssid = "Synthetic network";
    s.password = "dummy-password";
    s.pages.emplace_back(1, "192.0.2.11", "Desk");
    s.display = 70;
    s.ring = 0;
    s.reverse = true;
    s.timeout = 45;
    s.wakePage = 2;
    s.wakeMode = 1;
    s.brightnessStep = 3;
    s.hueStep = 20;
    s.presetDelay = 900;
    s.pages.emplace_back(2, "192.0.2.12", "Shelf");
    s.pages.emplace_back(3, "192.0.2.13");
    const auto backup = encode(s);
    assert(backup.find("password") == std::string::npos);
    assert(decode(encode(s, true), Settings{}, restored));
    assert(encode(restored) == backup && restored.password == s.password);
    assert(restored.wakePage == 2 && restored.wakeMode == 1);
    Settings badWake = s;
    badWake.wakePage = 4;
    assert(!decode(encode(badWake), s, restored));
    badWake.wakePage = 0;
    badWake.wakeMode = 3;
    assert(decode(encode(badWake), s, restored) && restored.wakeMode == 3);
    const auto storage = encode(badWake, true);
    assert(storage.find("\"wakeMode\":0") != std::string::npos);
    assert(decode(storage, Settings{}, restored) && restored.wakeMode == 3);
    badWake.wakeMode = 4;
    assert(!decode(encode(badWake), s, restored));
    assert(restored.pages.size() == 4 && restored.pages[2].name == "Shelf");
    for (const auto &host : {"192.0.2.11", "192.0.2.12", "bad/address"}) {
        Settings bad = s;
        bad.pages[3].host = host;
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
    assert(d.light().brightness == 92 && d.ring().g == 0); // 39% minus 3 points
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
