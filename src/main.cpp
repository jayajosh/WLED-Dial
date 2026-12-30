#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>
#include "web.h"

#include "board.h"
#include "network.h"
#include "library.h"
#include "ui.h"

namespace {
dial::Room controller;
bool displayReady, networkStarted;
bool setupOnly;
}

void setup() {
    config::load();
    displayReady = board::begin();
    if (!displayReady) return;
#ifdef DIAL_OFFLINE
    ui::colourCheck();
#endif
    delay(1500);
    board::startInputs();
#ifdef DIAL_OFFLINE
    controller.configure(config::active, true);
    Serial.println("Offline preview");
#else
    const bool forced = board::bootHeld();
    // Require a separate, deliberate hold in recovery. A stuck button
    // at startup must never erase settings.
    if (forced) {
        ui::notice("RECOVERY\nRelease for setup\nThen hold 10s\nto erase dial data");
        lv_timer_handler();
        const auto started=millis();
        while (board::bootHeld() && millis()-started<5000) delay(20);
        if (!board::bootHeld()) {
            delay(200);
            const auto released=millis();
            while (!board::bootHeld() && millis()-released<3000) delay(20);
            if (board::bootHeld()) {
                ui::notice("ERASE DIAL DATA\nRelease to cancel\nHold for 10s");
                lv_timer_handler();
                const auto held=millis();
                while (board::bootHeld() && millis()-held<10000) delay(20);
                if (millis()-held>=10000 && board::bootHeld() &&
                    library::clear() && config::save(config::defaults())) ESP.restart();
            }
        }
        ui::notice("");
    }
    setupOnly = forced || config::active.ssid.empty();
    controller.configure(config::active, setupOnly);
    WiFi.persistent(false);
    WiFi.setHostname(config::hostname);
    WiFi.mode(WIFI_STA);
    web::begin();
    if (setupOnly) {
        if (!web::hotspot(forced)) web::hotspot(true);
    } else {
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
#ifdef DIAL_ROOM
    uint32_t revision;
    dial::Presets menu;
    if (library::takeMenu(revision, menu)) {
        Serial.printf("All Lights: %u local presets loaded\n", unsigned(menu.size()));
        controller.setLibrary(revision, std::move(menu));
    }
#endif
    board::poll(controller, now);
    if (networkStarted && controller.configured()) {
        const bool previous = controller.anyOnline();
        network::service(controller, now);
        if (previous != controller.anyOnline())
            Serial.println(controller.anyOnline() ? "WLED: synced" : "WLED: lost contact");
    }
    const auto view = controller.view();
    ui::update(view);
    bool dark = false;
#ifndef DIAL_OFFLINE
    web::service(controller.anyOnline());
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
    board::showRing(dark || sleeping ? dial::Rgb{} :
                    dial::ringColour(view.light, view.mode, view.link, config::active.ring));
    lv_timer_handler();
    static uint32_t lastReport = 0;
    if (now - lastReport >= 60000) {
        lastReport = now;
        Serial.printf("Free heap=%u PSRAM=%u\n", ESP.getFreeHeap(), ESP.getFreePsram());
    }
    delay(5);
}
