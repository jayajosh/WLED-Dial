#include "board.h"

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <lvgl.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace board {
namespace {

// Elecrow RotaryScreen_1_28, revision 2222c053. See docs/HARDWARE.md.
constexpr int enable1 = 1, enable2 = 2, indicator = 40;
constexpr int clockPin = 10, mosi = 11, dc = 3, cs = 9, reset = 14, backlight = 46;
constexpr int sda = 6, scl = 7, touchReset = 13, touchInt = 5;
constexpr int phaseA = 45, phaseB = 42, buttonPin = 41;
constexpr int pixelPin = 48, pixelCount = 5;
constexpr uint8_t touchAddress = 0x15;
constexpr int size = 240;
dial::SleepTimer idle;
uint32_t infoStarted;
bool infoVisible = false;

class Panel : public lgfx::LGFX_Device {
    lgfx::Bus_SPI bus;
    lgfx::Panel_GC9A01 panel;
public:
    Panel() {
        auto spi = bus.config();
        spi.spi_host = SPI2_HOST;
        spi.spi_mode = 0;
        spi.freq_write = 80000000;
        spi.freq_read = 20000000;
        spi.spi_3wire = true;
        spi.use_lock = true;
        spi.dma_channel = SPI_DMA_CH_AUTO;
        spi.pin_sclk = clockPin;
        spi.pin_mosi = mosi;
        spi.pin_miso = -1;
        spi.pin_dc = dc;
        bus.config(spi);
        panel.setBus(&bus);

        auto lcd = panel.config();
        lcd.pin_cs = cs;
        lcd.pin_rst = reset;
        lcd.pin_busy = -1;
        lcd.memory_width = lcd.panel_width = size;
        lcd.memory_height = lcd.panel_height = size;
        lcd.offset_x = lcd.offset_y = lcd.offset_rotation = 0;
        lcd.dummy_read_pixel = 8;
        lcd.dummy_read_bits = 1;
        lcd.readable = false;
        lcd.invert = true;
        lcd.rgb_order = false;
        lcd.dlen_16bit = false;
        lcd.bus_shared = false;
        panel.config(lcd);
        setPanel(&panel);
    }
};

Panel screen;
extern const uint8_t logoStart[] asm("_binary_src_boot_png_start");
extern const uint8_t logoEnd[] asm("_binary_src_boot_png_end");
Adafruit_NeoPixel pixels(pixelCount, pixelPin, NEO_GRB + NEO_KHZ800);
QueueHandle_t edges;
dial::Encoder encoder;
dial::Button button;
dial::Gesture gesture;
bool touchBus;
uint32_t lastTouch;
uint32_t touchInterval = 12;

void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
    screen.pushImageDMA(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                        reinterpret_cast<lgfx::rgb565_t *>(pixels));
    screen.waitDMA();
    lv_display_flush_ready(display);
}

bool startPanel() {
    pinMode(backlight, OUTPUT);
    digitalWrite(backlight, LOW);
    if (!screen.init()) return false;
    screen.initDMA();
    screen.fillScreen(0);
    // The synchronous flush needs only one partial, DMA-capable strip.
    constexpr size_t bytes = size * 24 * sizeof(uint16_t);
    void *strip = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (!strip) return false;
    lv_init();
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    lv_display_t *display = lv_display_create(size, size);
    if (!display) {
        free(strip);
        return false;
    }
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, strip, nullptr, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);

    // Native opaque artwork: no scaling or blending on the write-only panel.
    if (!screen.drawPng(logoStart, logoEnd - logoStart, 0, 0)) {
        screen.fillScreen(0);
        Serial.println("Boot artwork: decode failed");
    }
    screen.waitDMA();
    screen.releasePngMemory();

    // Arduino-ESP32 2.x uses LEDC channel numbers.
    constexpr int channel = 0;
    if (!ledcSetup(channel, 5000, 8)) return false;
    ledcAttachPin(backlight, channel);
    ledcWrite(channel, config::active.display * 255 / 100);
    return true;
}

bool startTouch() {
    touchBus = Wire1.begin(sda, scl);
    if (!touchBus) return false;
    Wire1.setTimeOut(8);
    pinMode(touchInt, OUTPUT);
    digitalWrite(touchInt, HIGH);
    delay(1);
    digitalWrite(touchInt, LOW);
    delay(1);
    pinMode(touchReset, OUTPUT);
    digitalWrite(touchReset, LOW);
    delay(10);
    digitalWrite(touchReset, HIGH);
    delay(300);
    pinMode(touchInt, INPUT);
    Wire1.beginTransmission(touchAddress);
    Wire1.write(0xfe);
    Wire1.write(0xff);
    return Wire1.endTransmission() == 0;
}

void action(dial::Room &room,int key) {
    if (!key) room.press();
    if (key==1) room.undo();
    if (key==2) room.swipe(dial::Swipe::Up);
}

dial::Swipe readTouch(uint32_t now, dial::Room &dial) {
    if (!touchBus || now - lastTouch < touchInterval) return dial::Swipe::None;
    lastTouch = now;
    // GEST_ID, finger count and both coordinates in a single bounded transaction.
    Wire1.beginTransmission(touchAddress);
    Wire1.write(0x01);
    if (Wire1.endTransmission(false) != 0 ||
        Wire1.requestFrom(touchAddress, static_cast<size_t>(6), true) != 6) {
        touchInterval = 500;
        gesture = dial::Gesture{};
        return dial::Swipe::None;
    }
    touchInterval = 12;
    const uint8_t code = Wire1.read();
    const bool down = (Wire1.read() & 0x0f) != 0;
    const int xHigh = Wire1.read() & 0x0f;
    const int x = (xHigh << 8) | Wire1.read();
    const int yHigh = Wire1.read() & 0x0f;
    const int y = (yHigh << 8) | Wire1.read();
    if (down && (x >= size || y >= size)) return dial::Swipe::None;
    if (down && idle.activity(now)) dial.wake();
    if (idle.asleep() || idle.consumed(now, down)) {
        gesture = dial::Gesture{};
        return dial::Swipe::None;
    }
    const auto direction = gesture.sample(down, x, y, code, now);
    if (gesture.held(now)) {
        infoVisible = true;
        infoStarted = now;
    }
    if (gesture.doubleTap()) {
        Serial.println("Double tap");
        action(dial,config::active.tapAction);
    }
    return direction;
}

uint8_t IRAM_ATTR phases() {
    return (digitalRead(phaseA) << 1) | digitalRead(phaseB);
}

void IRAM_ATTR capture() {
    const uint8_t value = phases();
    xQueueSendFromISR(edges, &value, nullptr);
}

}  // namespace

bool begin() {
    Serial.begin(115200);
    delay(100);
    Serial.printf("Boot: reset=%d flash=%u PSRAM=%u free=%u\n", int(esp_reset_reason()),
                  ESP.getFlashChipSize(), ESP.getPsramSize(), ESP.getFreePsram());
    pinMode(indicator, OUTPUT);
    digitalWrite(indicator, LOW);
    pinMode(enable1, OUTPUT);
    pinMode(enable2, OUTPUT);
    digitalWrite(enable1, HIGH);
    digitalWrite(enable2, HIGH);
    pixels.begin();
    pixels.clear();
    pixels.show();
    Serial.printf("CST816D: %s\n", startTouch() ? "ack" : "no ack");
    const bool ready = startPanel();
    Serial.printf("GC9A01 + RGB565 DMA + backlight: %s\n", ready ? "initialised" : "failed");
    return ready;
}

void startInputs() {
    idle.activity(millis());
    pinMode(phaseA, INPUT);
    pinMode(phaseB, INPUT);
    pinMode(buttonPin, INPUT_PULLUP);
    button.reset(digitalRead(buttonPin) == LOW);
    edges = xQueueCreate(64, sizeof(uint8_t));
    if (edges) {
        encoder.reset(phases());
        attachInterrupt(digitalPinToInterrupt(phaseA), capture, CHANGE);
        attachInterrupt(digitalPinToInterrupt(phaseB), capture, CHANGE);
    }
    Serial.printf("Encoder: %s; switch: pull-up\n", edges ? "armed" : "queue failed");
}

bool bootHeld() { return digitalRead(buttonPin) == LOW; }

bool showAddress(uint32_t now) {
    if (now - infoStarted >= 20000) infoVisible = false;
    return infoVisible;
}

bool asleep(uint32_t now, bool keepAwake) {
    const bool sleep = idle.update(now, config::active.timeout, keepAwake);
    static bool off = false;
    static bool dimmed=false;
    const bool dim=idle.dim(now,config::active.dimAfter);
    if (sleep != off || dim!=dimmed) {
        dimmed=dim;
        ledcWrite(0, sleep ? 0 : config::active.display * 255 / (dim?400:100));
        Serial.println(sleep ? "Display: asleep" : "Display: awake");
    }
    off = sleep;
    return off;
}

void poll(dial::Room &dial, uint32_t now) {
    uint8_t value;
    while (edges && xQueueReceive(edges, &value, 0) == pdTRUE) {
        const int step = encoder.sample(value);
        if (step) {
            infoVisible = false;
            if (idle.activity(now)) dial.wake();
            if (idle.consumed(now, true)) continue;
            Serial.println(step > 0 ? "CW" : "CCW");
            static uint32_t prior=0;
            const auto view=dial.view();
            const bool fast=config::active.accelerate && prior && now-prior<65 &&
                            !view.panel && view.mode!=dial::Mode::Presets;
            dial.turn(step*(fast?3:1), now);
            prior=now;
        }
    }
    if (button.sample(digitalRead(buttonPin) == LOW, now)) {
        infoVisible = false;
        if (idle.activity(now)) dial.wake();
        else if (!idle.consumed(now, false)) {
            Serial.println("Press");
            action(dial,config::active.pressAction);
        }
    }
    const auto swipe = readTouch(now, dial);
    if (swipe != dial::Swipe::None) {
        infoVisible = false;
        Serial.println(swipe == dial::Swipe::Up ? "Swipe up" : swipe == dial::Swipe::Down ?
                       "Swipe down" : swipe == dial::Swipe::Left ? "Swipe left" : "Swipe right");
        using dial::Swipe;
        dial.swipe(!config::active.invertSwipe?swipe:swipe==Swipe::Left?Swipe::Right:
                   swipe==Swipe::Right?Swipe::Left:swipe==Swipe::Up?Swipe::Down:Swipe::Up);
    }
}

void showRing(dial::Rgb colour) {
    static uint32_t previous = 0;
    const uint32_t packed = pixels.Color(colour.r, colour.g, colour.b);
    if (previous == packed) return;
    previous = packed;
    pixels.fill(packed);
    pixels.show();
}

}  // namespace board
