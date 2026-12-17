#pragma once

#include <stdint.h>

namespace dial {

// A is bit 1. A rising with B low is clockwise on the reference unit.
class Encoder {
public:
    void reset(uint8_t phases) {
        previous = phases;
        quarters = 0;
    }

    int sample(uint8_t phases) {
        static const int8_t movement[16] = {
             0, -1,  1,  0,
             1,  0,  0, -1,
            -1,  0,  0,  1,
             0,  1, -1,  0
        };
        if ((previous ^ phases) == 3) quarters = 0;  // missed an edge
        quarters += movement[previous * 4 + phases];
        previous = phases;
        if (quarters < 4 && quarters > -4) return 0;
        const int detent = quarters / 4;
        quarters = 0;
        return detent;
    }

private:
    uint8_t previous = 0;
    int quarters = 0;
};

class Button {
public:
    // A switch held during boot must be released before it can issue a command.
    void reset(bool down) { stable = candidate = down; }

    bool sample(bool down, uint32_t now) {
        if (candidate != down) {
            candidate = down;
            changed = now;
        }
        if (stable == candidate || now - changed < 20) return false;
        stable = candidate;
        return stable;
    }

private:
    bool stable = false;
    bool candidate = false;
    uint32_t changed = 0;
};

enum class Swipe { None, Up, Down };

class Gesture {
public:
    bool doubleTap() const { return tapped; }
    bool held(uint32_t now) {
        if (!tracking || moved || consumed || now - started < 1500) return false;
        waiting = false;
        consumed = true;
        return true;
    }

    Swipe sample(bool down, int x, int y, uint8_t code, uint32_t now = 0) {
        tapped = false;
        if (!tracking && down) {
            startX = x;
            startY = y;
            tracking = true;
            consumed = false;
            started = now;
            moved = false;
            hardwareDouble = false;
        }
        if (!tracking) return Swipe::None;
        if (!down) tracking = false;  // CST816D may supply GEST_ID on release
        if (consumed) {
            waiting = false;
            return Swipe::None;
        }

        const int dx = down ? x - startX : 0;
        const int dy = down ? y - startY : 0;
        const int width = dx < 0 ? -dx : dx;
        const int height = dy < 0 ? -dy : dy;
        if (width > 14 || height > 14) moved = true;
        if (code == 0x0b) hardwareDouble = true;
        if (!down && !moved && now - started <= 240 && (code == 0 || code == 5 || code == 0x0b)) {
            const int dxTap = startX - tapX, dyTap = startY - tapY;
            const uint32_t gap = now - released;
            tapped = hardwareDouble || (waiting && gap >= 45 && gap <= 360 &&
                                         dxTap * dxTap + dyTap * dyTap <= 45 * 45);
            waiting = !tapped;
            released = now;
            tapX = startX;
            tapY = startY;
            return Swipe::None;
        }
        if (!down || moved || (code >= 1 && code <= 4)) waiting = false;
        if (code == 3 || code == 4 || (width >= 30 && width >= height)) {
            consumed = true;  // don't reinterpret a horizontal drag at its end
            return Swipe::None;
        }
        if (height >= 30 && height > width) {
            consumed = true;
            return dy < 0 ? Swipe::Up : Swipe::Down;
        }
        if (code == 1 || code == 2) {
            consumed = true;
            return code == 1 ? Swipe::Down : Swipe::Up;
        }
        return Swipe::None;
    }

private:
    bool tracking = false;
    bool consumed = false;
    int startX = 0;
    int startY = 0;
    int tapX = 0, tapY = 0;
    uint32_t started = 0, released = 0;
    bool waiting = false, moved = false, tapped = false, hardwareDouble = false;
};

}  // namespace dial
