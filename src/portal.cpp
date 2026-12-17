#include "portal.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <atomic>

namespace portal {
namespace {
std::atomic<bool> enabled{false};
TaskHandle_t task = nullptr;

// Answer ordinary single-question DNS requests only on the AP address.
// Return an empty response for IPv6 so phones can fall back to IPv4.
void answer(WiFiUDP &udp, IPAddress ip) {
    uint8_t packet[528];
    int n = udp.read(packet, 512);
    udp.flush();
    if (n < 17 || (packet[2] & 0xf8) || packet[4] || packet[5] != 1) return;
    int pos = 12;
    while (pos < n && packet[pos]) {
        if (packet[pos] > 63) return;
        pos += packet[pos] + 1;
    }
    if (pos + 5 > n || packet[pos + 3] || packet[pos + 4] != 1) return;
    const bool ipv4 = !packet[pos + 1] && packet[pos + 2] == 1;
    pos += 5;
    packet[2] = 0x81;
    packet[3] = 0x80;
    memset(packet + 6, 0, 6);
    if (ipv4) {
        packet[7] = 1;
        const uint8_t record[] = {0xc0,12, 0,1, 0,1, 0,0,0,0, 0,4, ip[0],ip[1],ip[2],ip[3]};
        memcpy(packet + pos, record, sizeof(record));
        pos += sizeof(record);
    }
    if (udp.beginPacket(udp.remoteIP(), udp.remotePort())) {
        udp.write(packet, pos);
        udp.endPacket();
    }
}

void serve(void *) {
    WiFiUDP udp;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const IPAddress ip = WiFi.softAPIP();
        if (!enabled || !udp.begin(ip, 53)) continue;
        Serial.println("Settings: captive DNS ready");
        while (enabled) {
            if (udp.parsePacket()) answer(udp, ip);
            else vTaskDelay(pdMS_TO_TICKS(10));
        }
        udp.stop();
    }
}
}
void start() {
    enabled = true;
    if (!task) xTaskCreate(serve, "SetupDNS", 4096, nullptr, 1, &task);
    if (task) xTaskNotifyGive(task);
}
void stop() { enabled = false; }
}
