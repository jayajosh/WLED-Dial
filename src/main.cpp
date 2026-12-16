#include <Arduino.h>
#include <lvgl.h>

#include "board.h"
#include "network.h"
#include "ui.h"

namespace {
dial::Dial controller(network::configured());
bool displayReady, networkStarted;
}

void setup() {
    displayReady = board::begin();
    if (!displayReady) return;
    ui::colourCheck();
    delay(1500);
    board::startInputs();
    if (controller.link() == dial::Link::Preview) {
        Serial.println("Offline preview");
    } else {
        networkStarted = network::begin();
        if (!networkStarted) controller.disconnected();
        Serial.println(networkStarted ? "WLED worker started" : "WLED worker unavailable");
    }
}

void loop() {
    if (!displayReady) {
        delay(1000);
        return;
    }
    const uint32_t now = millis();
    board::poll(controller, now);
    if (networkStarted) {
        const auto previous = controller.link();
        network::service(controller, now);
        if (previous != controller.link())
            Serial.println(controller.link() == dial::Link::Ready ? "WLED: synced" : "WLED: lost contact");
    }
    ui::update(controller, network::deviceName());
    board::showRing(controller.ring());
    lv_timer_handler();
    static uint32_t lastReport = 0;
    if (now - lastReport >= 60000) {
        lastReport = now;
        Serial.printf("Free heap=%u PSRAM=%u\n", ESP.getFreeHeap(), ESP.getFreePsram());
    }
    delay(5);
}
