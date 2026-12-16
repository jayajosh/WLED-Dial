#include <assert.h>
#include <initializer_list>
#include <stdint.h>
#include <stdio.h>

#include "dial.h"

using namespace dial;

static void encoder() {
    Encoder knob;
    knob.reset(0);
    const uint8_t cw[] = {2, 3, 1, 0};
    const uint8_t ccw[] = {1, 3, 2, 0};
    int steps = 0;
    for (int turn = 0; turn < 10; ++turn)
        for (auto phase : cw) steps += knob.sample(phase);
    assert(steps == 10);
    for (int turn = 0; turn < 10; ++turn)
        for (auto phase : ccw) steps += knob.sample(phase);
    assert(steps == 0);
    assert(!knob.sample(2) && !knob.sample(0));  // contact bounce
    assert(!knob.sample(3) && !knob.sample(0));  // two bits changed together
}

static void button() {
    Button key;
    key.reset(true);
    assert(!key.sample(true, 100));
    assert(!key.sample(false, 110));
    assert(!key.sample(false, 140));
    assert(!key.sample(true, 200));
    assert(!key.sample(false, 205));
    assert(!key.sample(true, 208));
    assert(!key.sample(true, 226));
    assert(key.sample(true, 228));
    assert(!key.sample(true, 800));
    assert(!key.sample(false, 810));
    assert(!key.sample(true, 815));
    assert(!key.sample(false, 820));
    assert(!key.sample(false, 840));
    assert(!key.sample(true, UINT32_MAX - 10));
    assert(key.sample(true, 10));  // millis rollover
}

static void touch() {
    Gesture finger;
    assert(finger.sample(true, 120, 180, 0) == Swipe::None);
    assert(finger.sample(true, 119, 140, 0) == Swipe::Up);
    assert(finger.sample(true, 120, 70, 2) == Swipe::None);
    assert(finger.sample(false, 0, 0, 2) == Swipe::None);
    assert(finger.sample(true, 120, 90, 0) == Swipe::None);
    assert(finger.sample(false, 0, 0, 1) == Swipe::Down);
    assert(finger.sample(true, 120, 90, 0) == Swipe::None);
    assert(finger.sample(true, 120, 141, 0) == Swipe::Down);
    assert(finger.sample(false, 0, 0, 0) == Swipe::None);
    for (int direction : {-1, 1}) {
        assert(finger.sample(true, 120, 100, 0) == Swipe::None);
        assert(finger.sample(true, 120 + direction * 80, 140, 0) == Swipe::None);
        assert(finger.sample(false, 0, 0, direction < 0 ? 3 : 4) == Swipe::None);
    }
    auto tap = [&](int x, uint32_t t, uint8_t code) {
        finger.sample(true, x, 120, 0, t);
        finger.sample(false, 0, 0, code, t + 60);
        return finger.doubleTap();
    };
    assert(!tap(120, 1000, 5));
    assert(tap(114, 1180, 5));
    assert(!tap(120, 1360, 0));
    assert(!tap(120, 1900, 0)); // too late
    assert(!tap(40, 2050, 0));  // too far apart
    finger.sample(true, 40, 120, 0, 2150);
    finger.sample(true, 40, 30, 0, 2200);
    finger.sample(false, 0, 0, 0, 2230);
    assert(!tap(40, 2300, 5));  // swipe interrupted the pair
    assert(tap(42, 2420, 0x0b));
    finger.sample(false, 0, 0, 0x0b, 2510);
    assert(!finger.doubleTap());
}

static void ringAndUndo() {
    Dial d(false);
    const auto initial = d.ring();
    assert(initial.b == 64 && initial.r == 0);
    d.turn(3, 10);
    d.turn(1, 200);
    assert(d.ring().b == 88 && d.light().brightness == 176);
    d.swipe(Swipe::Up);
    d.undo();
    assert(d.ring().b == 64);
    d.turn(2, 700);
    assert(d.ring().g != initial.g);
    d.swipe(Swipe::Up);
    assert(d.mode() == Mode::Presets && d.ring().b == 0);
    d.undo();
    d.swipe(Swipe::Down);
    assert(d.ring().g == initial.g);
    d.press();
    assert(!d.ring().b);
    d.undo();
    assert(d.ring().b == 64);
    d.undo();
    assert(d.light().on && d.next(3000).kind == Kind::Idle);
    d.swipe(Swipe::Down);
    d.turn(20, 3100);
    assert(d.light().brightness == 255 && d.ring().b == 128);
}

static void preview() {
    Dial d(false);
    assert(d.link() == Link::Preview && d.mode() == Mode::Brightness);
    int initial = d.light().brightness;
    d.turn(10);
    assert(d.light().brightness > initial);
    d.turn(-10);
    assert(d.light().brightness == initial);
    d.turn(-1000);
    assert(d.light().brightness == 1 && d.light().on);
    d.turn(1000);
    assert(d.light().brightness == 255);
    d.press();
    assert(!d.light().on);
    d.turn(-10);
    d.press();
    assert(d.light().on && d.light().brightness == 255);
    d.swipe(Swipe::None);
    assert(d.mode() == Mode::Brightness);
    d.swipe(Swipe::Up);
    assert(d.mode() == Mode::Hue);
    const int initialHue = hueOf(d.light().rgb);
    d.turn(73);
    assert(hueOf(d.light().rgb) == (initialHue + 5) % 360);
    d.turn(-73);
    assert(hueOf(d.light().rgb) == initialHue);
    assert(d.light().brightness == 255);
    d.swipe(Swipe::Down);
    assert(d.mode() == Mode::Brightness);
    assert(d.next(9000).kind == Kind::Idle);
    for (int h = 0; h < 360; ++h) assert(hueOf(wheel(h)) == h);
}

void testWled();

int main() {
    encoder();
    button();
    touch();
    preview();
    ringAndUndo();
    puts("PASS: quadrature, debounce, swipes, offline controls and hue wheel");
    testWled();
}
