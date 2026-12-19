#include "library.h"
#include <ArduinoJson.h>
#include <cassert>
#include <cstdio>

static void destinations(const std::string &stored) {
    library::Catalog catalog;
    dial::Presets menu;
    assert(catalog.decode(stored, menu) && catalog.revision() == 1);
    assert(menu.size() == 2 && menu[0].id == 1 && menu[1].name == "Night");
    JsonDocument live, body;
    assert(!deserializeJson(live, R"({
      "state":{"on":true,"bri":70,"seg":[
        {"id":7,"start":10,"stop":60,"lc":7,"c1":0,"c2":0,"c3":0,"o1":false,"o2":true,"o3":false,"si":0},
        {"id":4,"stop":0},
        {"id":2,"stop":90,"c1":0,"c2":0,"c3":0,"o1":false,"o2":true,"o3":false,"si":0}]},
      "info":{"leds":{"seglc":[1,7]},"live":false},
      "effects":["Solid","Other","Flow"],"palettes":["Default","Ocean"]})"));
    auto patch = [&](int number) { return catalog.patch(number, live.as<JsonObjectConst>()); };
    assert(patch(0).empty() && patch(3).empty());
    assert(!deserializeJson(body, patch(1)));
    assert(body.size() == 5 && body["on"] == true && body["bri"] == 201 && body["tt"] == 42);
    assert(body["udpn"]["nn"] == true && body["seg"].size() == 2);
    for (int i = 0; i < 2; ++i) {
        auto seg = body["seg"][i].as<JsonObjectConst>();
        assert(seg["id"] == (i ? 2 : 7) && seg["fx"] == 2 && seg["pal"] == 1);
        assert(seg["cct"] == 3400 && seg["col"][0][3] == 80);
        assert(seg["o1"] == true && seg["o2"] == false && seg["o3"] == true);
        assert(seg["start"].isNull() && seg["stop"].isNull() && seg["bm"].isNull());
    }
    live["info"]["live"] = true;
    assert(patch(1).empty() && patch(2).empty());
    live["info"]["live"] = false;
    live["state"]["seg"][2]["frz"] = true;
    assert(patch(1).empty());
    live["state"]["seg"][2]["frz"] = false;
    live["state"]["seg"][2]["id"] = 7;
    assert(patch(1).empty());
    live["state"]["seg"][2]["id"] = 2;
    live["state"]["seg"][2]["lc"] = 1;
    assert(patch(1).empty());
    live["state"]["seg"][2]["lc"] = 7;
    live["state"]["seg"][2].remove("o1");
    assert(patch(1).empty());
    live["state"]["seg"][2]["o1"] = false;
    live["effects"][1] = "Flow";
    assert(patch(1).empty());
    live["effects"][1] = "Other";
    live["palettes"][1] = "Missing";
    assert(patch(1).empty());
    assert(!deserializeJson(body, patch(2)));
    assert(body.size() == 3 && body["on"] == false && body["bri"] == 8);
    assert(catalog.decode(R"({"version":1,"revision":2,"items":[
        {"name":"Layers","seg":[{"cct":128,"col":[[1,2,3,0]]},{"bri":88}]},
        {"name":"Matrix","seg":[{"fx":"2D Rain"}]}]})", menu));
    live["state"]["seg"][0]["lc"] = 1;
    assert(!deserializeJson(body, patch(1)));
    assert(body["seg"][0]["col"][0].size() == 3 && body["seg"][0]["cct"].isNull());
    assert(body["seg"][1]["id"] == 2 && body["seg"][1]["bri"] == 88);
    live["state"]["seg"].remove(2);
    assert(patch(1).empty());
    live["effects"][2] = "2D Rain";
    assert(patch(2).empty());
    live["state"]["seg"][0]["startY"] = 1;
    live["state"]["seg"][0]["stopY"] = 4;
    assert(!patch(2).empty());
    assert(!catalog.decode(R"({"version":1,"revision":3,"items":[{"name":"Unsafe","ps":1}]})", menu));
}

int main() {
    std::string stored = library::empty;
    const std::string batch = R"({"revision":0,"import":[
        {"name":"Aurora","bri":201,"transition":42,"on":true,
         "seg":[{"on":true,"bri":180,"col":[[12,24,48,80],[4,8,16,32],[2,3,4,5]],
                 "fx":"Flow","pal":"Ocean","sx":101,"ix":215,"cct":3400,"c1":4,"c2":5,
                 "c3":31,"o1":true,"o2":false,"o3":true,"si":2,"bm":0}]},
        {"name":"Night","on":false,"bri":8}]})";
    assert(!library::change(stored, batch));
    destinations(stored);
    JsonDocument doc;
    assert(!deserializeJson(doc, stored));
    assert(doc["revision"].as<int>() == 1 && doc["items"].size() == 2);
    auto part = doc["items"][0]["seg"][0].as<JsonObjectConst>();
    assert(part["col"][2][3] == 5 && part["cct"] == 3400 && part["fx"] == "Flow");
    assert(part["o2"] == false && part["sx"] == 101 && part["bm"] == 0);
    const auto original = stored;
    // Re-open the serialized copy without a controller or an in-memory catalogue.
    stored.assign(original.data(), original.size());
    for (const std::string &request : {
             batch, // stale revision
             std::string(R"({"revision":1,"import":[{"name":"aUrOra","bri":42}]})"),
             std::string(R"({"revision":1,"import":[{"name":"Fresh","on":true},{"name":"Bad","ps":2}]})"),
             std::string(R"({"revision":1,"index":0,"edit":{"name":"Changed","bri":32}})"),
             std::string(R"({"revision":1,"index":1,"remove":true,"confirmed":false})"),
             std::string(R"({"revision":1,"index":9,"remove":true,"confirmed":true})"),
             std::string(R"({"revision":1,"index":0,"edit":{"name":"Night","bri":32},"confirmed":true})")}) {
        assert(library::change(stored, request));
        assert(stored == original);
    }
    for (auto field : {R"("start":1)", R"("stop":0)", R"("id":4)", R"("psave":1)",
                       R"("i":[0,1])", R"("playlist":{})", R"("fx":3)", R"("o2":1)",
                       R"("c3":32)", R"("cct":900)", R"("col":[[1,2,300]])", R"("sx":"~")"}) {
        std::string request = R"({"revision":1,"import":[{"name":"Bad","seg":[{"bri":90,)";
        request += field;
        request += "}]}]}";
        assert(library::change(stored, request) && stored == original);
    }
    assert(!library::change(stored,
        R"({"revision":1,"index":0,"edit":{"name":"New","bri":91,"seg":[{"cct":0}]},"confirmed":true})"));
    assert(!library::change(stored, R"({"revision":2,"index":1,"remove":true,"confirmed":true})"));
    assert(!deserializeJson(doc, stored) && doc["revision"].as<int>() == 3);
    assert(doc["items"].size() == 1 && doc["items"][0]["bri"].as<int>() == 91);
    assert(stored.find("Night") == std::string::npos && stored.find("Aurora") == std::string::npos);
    assert(!library::change(stored, R"({"revision":3,"index":0,"remove":true,"confirmed":true})"));
    assert(!deserializeJson(doc, stored) && doc["items"].size() == 0);
    puts("PASS: local preset round trip, batch atomicity, stale edits, validation, confirmation and removal");
}
