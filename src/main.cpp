#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>
#include "web.h"

#include "board.h"
#include "network.h"
#include "ui.h"

namespace {
dial::Dial controller(false);
bool displayReady, networkStarted;
bool setupOnly;
}

void setup() {
    config::load();
    displayReady = board::begin();
    if (!displayReady) return;
    ui::colourCheck();
    delay(1500);
    board::startInputs();
    controller.configure(config::active);
#ifdef DIAL_OFFLINE
    Serial.println("Offline preview");
#else
    const bool forced = board::bootHeld();
    setupOnly = forced || config::active.ssid.empty();
    WiFi.persistent(false);
    WiFi.setHostname(config::hostname);
    WiFi.mode(WIFI_STA);
    web::begin();
    if (setupOnly) {
        if (!web::hotspot(forced)) web::hotspot(true);
    } else {
        controller = dial::Dial(network::configured());
        controller.configure(config::active);
        networkStarted = network::begin();
        if (!networkStarted) controller.disconnected();
        Serial.println(networkStarted ? "WLED worker started" : "WLED worker unavailable");
    }
#endif
}

void loop() {
    if (!displayReady) {
        delay(1000);
        return;
    }
    const uint32_t now = millis();
    board::poll(controller, now);
    if (networkStarted && network::configured()) {
        const auto previous = controller.link();
        network::service(controller, now);
        if (previous != controller.link())
            Serial.println(controller.link() == dial::Link::Ready ? "WLED: synced" : "WLED: lost contact");
    }
    ui::update(controller, config::active.name.empty() ? network::deviceName() : config::active.name.c_str());
    bool dark = false;
#ifndef DIAL_OFFLINE
    web::service(controller.link() == dial::Link::Ready);
    const bool setup = web::inSetup() && (setupOnly || !WiFi.isConnected());
    const bool info = board::showAddress(now);
    static uint32_t lastNotice;
    static int previousNotice = -1;
    const int notice = info ? 2 : setup ? 1 : 0;
    if (notice != previousNotice || (notice && now - lastNotice >= 1000)) {
        char text[160] = {};
        if (info) {
            const String address = (setup ? WiFi.softAPIP() : WiFi.localIP()).toString();
            if (setup)
                snprintf(text, sizeof(text), "WEB SETTINGS\nhttp://%s\n\nMaintenance code\n%s",
                         address.c_str(), web::maintenanceCode());
            else
                snprintf(text, sizeof(text), "WEB SETTINGS\nhttp://%s.local\n%s\n\nMaintenance code\n%s",
                         config::hostname, WiFi.isConnected() ? address.c_str() : "Connecting...",
                         web::maintenanceCode());
        } else if (setup) {
            snprintf(text, sizeof(text), "JOIN WI-FI\n%s\n%s\n\nOpen in browser\n%s",
                     web::hotspotName(), web::passwordRequired() ? "Password required" : "No password",
                     WiFi.softAPIP().toString().c_str());
        }
        ui::notice(text);
        previousNotice = notice;
        lastNotice = now;
    }
    dark = notice != 0;
#endif
    const bool sleeping = board::asleep(now, dark);
    board::showRing(dark || sleeping ? dial::Rgb{} : controller.ring());
    lv_timer_handler();
    static uint32_t lastReport = 0;
    if (now - lastReport >= 60000) {
        lastReport = now;
        Serial.printf("Free heap=%u PSRAM=%u\n", ESP.getFreeHeap(), ESP.getFreePsram());
    }
    delay(5);
}
