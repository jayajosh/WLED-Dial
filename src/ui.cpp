#include "ui.h"

#include <lvgl.h>
#include <stdio.h>
#include <string.h>

namespace ui {
namespace {

constexpr uint32_t background = 0x07101e;
constexpr uint32_t track = 0x25354a;
constexpr uint32_t accent = 0x45ceff;
constexpr uint32_t muted = 0x9db1c8;
constexpr uint32_t warning = 0xffba59;
lv_obj_t *title, *value, *power, *status, *swatch, *marker, *presetName;
int presetCount, presetIndex, presetId;
bool browsing, applying;
dial::Light shown;
dial::Link link;
dial::Mode mode;

lv_color_t colour(dial::Rgb rgb) { return lv_color_make(rgb.r, rgb.g, rgb.b); }

lv_obj_t *label(int y, const char *text) {
    lv_obj_t *obj = lv_label_create(lv_screen_active());
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_color(obj, lv_color_white(), 0);
    lv_obj_align(obj, LV_ALIGN_CENTER, 0, y);
    return obj;
}

lv_obj_t *disc(int diameter, int border) {
    lv_obj_t *obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, diameter, diameter);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, border, 0);
    lv_obj_set_style_border_color(obj, lv_color_white(), 0);
    lv_obj_center(obj);
    return obj;
}

void drawRing(lv_event_t *event) {
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center = {120, 120};
    arc.radius = 111;
    arc.width = 14;
    if (mode == dial::Mode::Brightness) {
        arc.rounded = true;
        arc.start_angle = 130;
        arc.end_angle = 50;
        arc.color = lv_color_hex(track);
        lv_draw_arc(layer, &arc);
        if (shown.brightness) {
            arc.end_angle = (130 + (280 * shown.brightness + 127) / 255) % 360;
            arc.color = lv_color_hex(shown.on ? accent : 0x536782);
            lv_draw_arc(layer, &arc);
        }
    } else if (mode == dial::Mode::Presets) {
        const lv_area_t clip = layer->_clip_area;
        if (!presetCount) {
            arc.start_angle = 0;
            arc.end_angle = 360;
            arc.color = lv_color_hex(track);
            lv_draw_arc(layer, &arc);
        }
        // Keep the original noon seam. Start just left of it unless a
        // dense tick lands exactly at zero degrees after rounding down.
        const int firstSlot = presetCount > 180 ? 0 : presetCount - 1;
        for (int i = 0; i < presetCount; ++i) {
            const bool selected = presetIndex >= 0 && i == (firstSlot + presetIndex) % presetCount;
            arc.color = lv_color_hex(selected ? (browsing ? warning : accent) : 0x435774);
            if (presetCount > 90) {
                const int angle = (i * 360 + 180) / presetCount;
                const int x = lv_trigo_sin(angle), y = -lv_trigo_cos(angle);
                lv_draw_line_dsc_t line;
                lv_draw_line_dsc_init(&line);
                line.color = arc.color;
                line.width = selected ? 3 : 1;
                const int inner = selected ? 91 : 98;
                line.p1 = {120 + inner * x / LV_TRIGO_SIN_MAX, 120 + inner * y / LV_TRIGO_SIN_MAX};
                line.p2 = {120 + 111 * x / LV_TRIGO_SIN_MAX, 120 + 111 * y / LV_TRIGO_SIN_MAX};
                if (line.p1.y <= clip.y2 + 16 && line.p1.y >= clip.y1 - 16) lv_draw_line(layer, &line);
                continue;
            }
            const int gap = presetCount <= 12 ? 4 : presetCount <= 36 ? 2 : 1;
            const int start = i * 360 / presetCount;
            const int end = (i + 1) * 360 / presetCount;
            arc.start_angle = (270 + start + gap / 2) % 360;
            arc.end_angle = (270 + end - (gap + 1) / 2) % 360;
            arc.width = selected ? 18 : 11;
            lv_area_t bounds;
            lv_draw_arc_get_area(120, 120, arc.radius, arc.start_angle, arc.end_angle,
                                 arc.width, false, &bounds);
            lv_area_increase(&bounds, 2, 2);
            if (_lv_area_intersect(&layer->_clip_area, &clip, &bounds)) lv_draw_arc(layer, &arc);
        }
        layer->_clip_area = clip;
    } else {
        // Red at twelve o'clock. LVGL 9.1 otherwise draws every sector
        // across the entire circle for each 24-row display strip.
        const lv_area_t clip = layer->_clip_area;
        for (int a = 0; a < 360; a += 6) {
            arc.start_angle = a;
            arc.end_angle = (a + 7) % 360;
            lv_area_t bounds;
            lv_draw_arc_get_area(120, 120, arc.radius, arc.start_angle, arc.end_angle,
                                 arc.width, false, &bounds);
            lv_area_increase(&bounds, 2, 2);
            if (!_lv_area_intersect(&layer->_clip_area, &clip, &bounds)) continue;
            arc.color = colour(dial::wheel(a + 93));
            lv_draw_arc(layer, &arc);
        }
        layer->_clip_area = clip;
    }
}

void controls() {
    lv_obj_t *screen = lv_screen_active();
    lv_obj_clean(screen);
    lv_obj_add_event_cb(screen, drawRing, LV_EVENT_DRAW_MAIN, nullptr);
    title = label(-55, "");
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(muted), 0);
    value = label(0, "");
    lv_obj_set_style_text_font(value, &lv_font_montserrat_48, 0);
    presetName = label(-3, "");
    lv_obj_set_style_text_font(presetName, &lv_font_montserrat_24, 0);
    lv_label_set_long_mode(presetName, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_width(presetName, 174);
    lv_obj_set_style_text_align(presetName, LV_TEXT_ALIGN_CENTER, 0);
    swatch = disc(68, 1);
    marker = disc(20, 3);
    lv_obj_set_style_bg_color(marker, lv_color_hex(background), 0);
    power = label(49, "");
    status = label(71, "");
    lv_label_set_long_mode(status, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_width(status, 140);
    lv_obj_set_style_text_align(status, LV_TEXT_ALIGN_CENTER, 0);
}

}  // namespace

void notice(const char *text) {
    static lv_obj_t *overlay = nullptr;
    if (!*text) {
        if (overlay) lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!overlay) {
        overlay = label(0, "");
        lv_obj_set_width(overlay, 240);
        lv_obj_set_style_text_align(overlay, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(overlay, 8, 0);
        lv_obj_set_style_bg_color(overlay, lv_color_hex(background), 0);
        lv_obj_set_style_bg_opa(overlay, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_ver(overlay, 90, 0);
    }
    if (strcmp(lv_label_get_text(overlay), text)) lv_label_set_text(overlay, text);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_HIDDEN);
}

void colourCheck() {
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(background), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    constexpr uint32_t colours[] = {0xff0000, 0x00ff00, 0x0000ff};
    const char *names[] = {"RED", "GREEN", "BLUE"};
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *patch = disc(54, 0);
        lv_obj_set_style_bg_color(patch, lv_color_hex(colours[i]), 0);
        lv_obj_align(patch, LV_ALIGN_CENTER, (i - 1) * 66, -12);
        lv_obj_align(label(36, names[i]), LV_ALIGN_CENTER, (i - 1) * 66, 36);
    }
    lv_refr_now(nullptr);
}

void update(const dial::Dial &dial, const char *deviceName) {
    const auto &next = dial.light();
    const char *message = dial.link() == dial::Link::Preview ? "OFFLINE PREVIEW" :
                          dial.link() == dial::Link::Connecting ? "CONNECTING" :
                          dial.link() == dial::Link::Ready ? (*deviceName ? deviceName : "WLED") :
                          next.brightness ? "STALE" : "UNREACHABLE";
    const bool labelChanged = !status || strcmp(lv_label_get_text(status), message) != 0;
    const bool presets = dial.mode() == dial::Mode::Presets;
    const int index = presets ? dial.selected() : -1;
    const int count = int(dial.presets().size());
    const auto *entry = presets && count ? &dial.presets()[index < 0 ? 0 : index] : nullptr;
    const char *name = entry ? entry->name.c_str() : dial.emptyMessage();
    const int id = entry ? entry->id : -1;
    const bool selectionChanged = presets && (!presetName || index != presetIndex ||
        id != presetId || count != presetCount || browsing != dial.browsing() ||
        applying != dial.loading() || strcmp(lv_label_get_text(presetName), name) != 0);
    if (!labelChanged && !selectionChanged && link == dial.link() && mode == dial.mode() &&
        shown.on == next.on && shown.brightness == next.brightness &&
        shown.segment == next.segment && shown.rgb.r == next.rgb.r &&
        shown.rgb.g == next.rgb.g && shown.rgb.b == next.rgb.b) return;
    const bool redrawRing = !title || selectionChanged || dial.mode() != mode ||
                            (mode == dial::Mode::Brightness &&
                             (shown.on != next.on || shown.brightness != next.brightness));
    if (!title) controls();
    link = dial.link();
    mode = dial.mode();
    shown = next;
    presetCount = count;
    presetIndex = index;
    presetId = id;
    browsing = dial.browsing();
    applying = dial.loading();
    const bool hue = mode == dial::Mode::Hue;
    const bool available = hue && shown.segment >= 0;
    lv_obj_update_flag(presetName, LV_OBJ_FLAG_HIDDEN, !presets);
    lv_obj_update_flag(swatch, LV_OBJ_FLAG_HIDDEN, !available);
    lv_obj_update_flag(marker, LV_OBJ_FLAG_HIDDEN, !available);
    lv_obj_update_flag(value, LV_OBJ_FLAG_HIDDEN, available || presets);
    if (presets) {
        if (entry) lv_label_set_text_fmt(title, "PRESET %d", id);
        else lv_label_set_text(title, "PRESETS");
        if (strcmp(lv_label_get_text(presetName), name)) lv_label_set_text(presetName, name);
        if (applying) lv_label_set_text(power, "APPLYING");
        else if (index >= 0) lv_label_set_text_fmt(power, "%d / %d", index + 1, count);
        else lv_label_set_text(power, entry ? "TURN TO SELECT" : "");
    } else {
        lv_label_set_text(title, hue ? (available ? "HUE" : "NO COLOUR") : "BRIGHTNESS");
        lv_label_set_text(power, !shown.brightness ? "" : shown.on ? "ON" : "OFF");
    }
    if (available) {
        const int angle = dial::hueOf(shown.rgb);
        lv_obj_set_style_bg_color(swatch, colour(shown.rgb), 0);
        lv_obj_align(marker, LV_ALIGN_CENTER, lv_trigo_sin(angle) * 104 / LV_TRIGO_SIN_MAX,
                     -lv_trigo_cos(angle) * 104 / LV_TRIGO_SIN_MAX);
    } else if (!presets) {
        char text[8] = "--";
        if (!hue && shown.brightness) {
            const int percent = (shown.brightness * 100 + 127) / 255;
            snprintf(text, sizeof(text), "%d%%", percent ? percent : 1);
        }
        lv_label_set_text(value, text);
    }
    lv_obj_set_style_text_color(power, lv_color_hex(browsing ? warning : shown.on ? accent : muted), 0);
    if (labelChanged) lv_label_set_text(status, message);
    lv_obj_set_style_text_color(status, lv_color_hex(link == dial::Link::Ready ? muted : warning), 0);
    if (redrawRing) lv_obj_invalidate(lv_screen_active());
}

}  // namespace ui
