#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <lvgl.h>

#include "ui.h"

namespace {
alignas(4) uint16_t strip[24 * 240];
uint16_t frame[240][240];

void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
    assert(area->x1 >= 0 && area->y1 >= 0 && area->x2 < 240 && area->y2 < 240);
    const size_t bytes = lv_area_get_width(area) * sizeof(uint16_t);
    for (int y = area->y1; y <= area->y2; ++y) {
        memcpy(&frame[y][area->x1], pixels, bytes);
        pixels += bytes;
    }
    lv_display_flush_ready(display);
}

bool visible(const char *text) {
    lv_obj_t *root = lv_screen_active();
    for (unsigned i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t *child = lv_obj_get_child(root, i);
        if (lv_obj_check_type(child, &lv_label_class) &&
            !lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) &&
            !strcmp(lv_label_get_text(child), text)) return true;
    }
    return false;
}

void render(dial::Dial &d, const char *name = "") {
    ui::update(d, name);
    lv_refr_now(nullptr);
}
}  // namespace

int main() {
    lv_init();
    auto *display = lv_display_create(240, 240);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, strip, nullptr, sizeof(strip), LV_DISPLAY_RENDER_MODE_PARTIAL);
    ui::colourCheck();
    assert(frame[108][54] == 0xf800 && frame[108][120] == 0x07e0 && frame[108][186] == 0x001f);
    dial::Dial preview(false);
    render(preview);
    assert(visible("BRIGHTNESS") && visible("50%") && visible("OFFLINE PREVIEW"));
    assert(!visible("RED") && frame[120][16] != frame[120][224]);
    preview.turn(10);
    render(preview);
    assert(visible("97%"));
    preview.press();
    render(preview);
    assert(visible("OFF"));
    preview.press();
    preview.swipe(dial::Swipe::Up);
    render(preview);
    assert(visible("HUE") && !visible("97%"));
    const auto initial = frame[120][120];
    for (int a = 0; a < 360; ++a) {
        const int x = 120 + 104 * lv_trigo_sin(a) / LV_TRIGO_SIN_MAX;
        const int y = 120 - 104 * lv_trigo_cos(a) / LV_TRIGO_SIN_MAX;
        if (a < 203 || a > 217) assert(frame[y][x] != frame[0][0]);
    }
    preview.turn(6);
    render(preview);
    assert(frame[120][120] != initial && frame[120][120] == 0x001f);
    assert(frame[16][120] != frame[224][120]);  // distinct sectors of hue ring
    dial::Dial paired(true);
    render(paired);
    assert(visible("CONNECTING") && visible("--"));
    assert(paired.next(0).kind == dial::Kind::Read);
    paired.finish(10, false, {});
    render(paired);
    assert(visible("UNREACHABLE"));
    assert(paired.next(2010).kind == dial::Kind::Read);
    dial::Light light;
    light.on = true;
    light.brightness = 255;
    paired.finish(2020, true, light);
    render(paired);
    assert(visible("WLED") && visible("100%"));
    render(paired, "Test Device");
    assert(visible("Test Device") && !visible("WLED"));
    render(paired, "A longer test device name");
    assert(visible("A longer test device name") && visible("100%"));
    paired.disconnected();
    render(paired, "Test Device");
    assert(visible("STALE") && visible("100%"));
    paired.swipe(dial::Swipe::Up);
    render(paired);
    assert(visible("NO COLOUR") && visible("--"));
    paired.swipe(dial::Swipe::Up);
    paired.setPresets({});
    render(paired);
    assert(visible("PRESETS") && visible("No presets"));
    paired.setPresets({{3, "First"}, {19, "Second"}});
    light.preset = 3;
    assert(paired.next(2100).kind == dial::Kind::Read);
    paired.finish(2110, true, light);
    render(paired);
    assert(visible("PRESET 3") && visible("First") && visible("1 / 2"));
    const auto selected = frame[120][16], unselected = frame[120][224];
    assert(selected != unselected);
    paired.turn(1, 2120);
    render(paired);
    assert(visible("Second") && visible("2 / 2") && frame[120][16] == unselected);
    assert(frame[120][224] != unselected);
    paired.undo();
    render(paired);
    assert(visible("First") && frame[120][16] == selected);
    paired.setPresets({{3, "First"}, {19, "Second"}, {24, "Third"}});
    render(paired);
    assert(frame[16][120] != selected && frame[16][120] != unselected); // noon gap
    assert(frame[68][30] == selected && frame[68][210] == unselected);
    paired.turn(1, 2130);
    render(paired);
    assert(visible("Second") && frame[68][210] != unselected && frame[68][30] == unselected);
    paired.turn(1, 2140);
    render(paired);
    assert(visible("Third") && frame[224][120] != unselected && frame[68][210] == unselected);
    paired.undo();
    dial::Presets dense;
    for (int i = 1; i <= 250; ++i) dense.push_back({i, "Long scrolling preset name"});
    paired.setPresets(dense);
    render(paired);
    assert(visible("3 / 250") && visible("Long scrolling preset name"));
    puts("PASS: LVGL RGB565 patches, arc, preview, hue ring, swatch and connection states");
}
