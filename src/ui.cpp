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
lv_obj_t *title, *value, *power, *status, *swatch, *marker, *presetName, *position;
int lastPage, lastCount, lastOn, lastOnline;
bool mixedValue, mixedPower;
dial::Rgb colours[config::maxDevices];
int colourCount;
int presetCount, presetIndex, presetId, presetSkipped, presetTotal;
dial::Rgb gradient[8];
int stops;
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
    if (stops) {
        for (int i=0;i<stops;++i) {
            arc.start_angle=i*360/stops;
            arc.end_angle=(i+1)*360/stops;
            arc.color=colour(gradient[i]);
            lv_draw_arc(layer,&arc);
        }
    } else if (mode == dial::Mode::Brightness) {
        arc.rounded = true;
        arc.start_angle = 130;
        arc.end_angle = 50;
        arc.color = lv_color_hex(track);
        lv_draw_arc(layer, &arc);
        if (shown.on && shown.brightness) {
            arc.end_angle = (130 + (280 * shown.brightness + 127) / 255) % 360;
            arc.color = lv_color_hex(accent);
            lv_draw_arc(layer, &arc);
        }
    } else if (mode == dial::Mode::Temperature) {
        // Warm through neutral to cool. The marker uses the same 280° sweep.
        for (int i = 0; i < 28; ++i) {
            arc.start_angle = (130 + i * 10) % 360;
            arc.end_angle = (arc.start_angle + 11) % 360;
            arc.color = i < 14 ? lv_color_mix(lv_color_hex(0xfff6e4), lv_color_hex(0xff9333), i * 19)
                               : lv_color_mix(lv_color_hex(0x65baff), lv_color_hex(0xfff6e4), (i - 14) * 19);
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

// The centre swatch shows one sector per colour-capable group member.
// Use the object's actual position during a horizontal page transition.
void drawSwatch(lv_event_t *event) {
    if (colourCount < 2) return;
    lv_area_t bounds;
    lv_obj_get_coords(swatch, &bounds);
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center = {bounds.x1 + 34, bounds.y1 + 34};
    arc.radius = arc.width = 33;
    for (int i = 0; i < colourCount; ++i) {
        arc.start_angle = (270 + 360 * i / colourCount) % 360;
        arc.end_angle = (270 + 360 * (i + 1) / colourCount) % 360;
        arc.color = colour(colours[i]);
        lv_draw_arc(lv_event_get_layer(event), &arc);
    }
}

void controls() {
    lv_obj_t *screen = lv_screen_active();
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen,lv_color_hex(background),0);
    lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(screen, drawRing, LV_EVENT_DRAW_MAIN, nullptr);
    position = label(-76, "");
    lv_obj_set_style_text_color(position, lv_color_hex(accent), 0);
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
    lv_obj_add_event_cb(swatch, drawSwatch, LV_EVENT_DRAW_MAIN_END, nullptr);
    marker = disc(20, 3);
    lv_obj_set_style_bg_color(marker, lv_color_hex(background), 0);
    power = label(49, "");
    status = label(71, "");
    lv_label_set_long_mode(status, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_width(status, 140);
    lv_obj_set_style_text_align(status, LV_TEXT_ALIGN_CENTER, 0);
}

void slide(void *, int32_t offset) {
    for (auto *obj : {title, value, swatch, presetName, power, status})
        lv_obj_set_style_translate_x(obj, offset, 0);
}

void transition(int direction) {
    lv_anim_delete(position, slide);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, position);
    lv_anim_set_exec_cb(&anim, slide);
    lv_anim_set_values(&anim, direction * 24, 0);
    lv_anim_set_duration(&anim, 160);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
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
        lv_obj_set_parent(overlay,lv_layer_top());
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

void update(const dial::View &v) {
    if (v.panel) {
        if (!title) controls();
        const auto &p=*v.panel;
        const char *text=p.limit?p.display.c_str():p.index<0?"Turn to select":p.choice.name;
        char footer[64];
        snprintf(footer,sizeof(footer),"%s",v.unconfirmed?"UNCONFIRMED":p.pending?"SELECTING":
                 v.link!=dial::Link::Ready?"OFFLINE":!v.light.on?"OFF":p.mixed?"MIXED":"");
        if (!*footer && p.index>=0) snprintf(footer,sizeof(footer),"%d / %d",p.index+1,int(p.rows.size()));
        if (v.total && v.unconfirmed) snprintf(footer,sizeof(footer),"%d UNCONFIRMED",v.unconfirmed);
        if (mode==dial::Mode::Presets && presetId==-2 && !strcmp(lv_label_get_text(title),p.title.c_str()) &&
            !strcmp(lv_label_get_text(presetName),text) && !strcmp(lv_label_get_text(power),footer) &&
            !strcmp(lv_label_get_text(status),v.name) && stops==p.colours &&
            !memcmp(gradient,p.preview,sizeof(gradient))) return;
        mode=dial::Mode::Presets;
        presetId=-2;
        presetIndex=p.index;
        presetCount=int(p.rows.size());
        stops=p.colours;
        memcpy(gradient,p.preview,sizeof(gradient));
        for (auto obj:{marker,swatch,value}) lv_obj_add_flag(obj,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(presetName,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(title,p.title.c_str());
        lv_label_set_text(presetName,text);
        lv_label_set_text(power,footer);
        lv_label_set_text(status,v.name);
        lv_obj_invalidate(lv_screen_active());
        return;
    }
    if (presetId==-2) { lastPage=-1; stops=0; }
    const auto &next = v.light;
    const char *message = v.duplicate ? "DUPLICATE" :
                          v.link == dial::Link::Preview ? "OFFLINE PREVIEW" :
                          v.link == dial::Link::Connecting ? "CONNECTING" :
                          v.link == dial::Link::Ready ? (*v.name ? v.name : "WLED") :
                          next.brightness ? "STALE" : "UNREACHABLE";
    char detail[128];
    if (v.unconfirmed) {
        if (v.total) snprintf(detail, sizeof(detail), "%d unconfirmed - %d/%d online", v.unconfirmed, v.online, v.total);
        else snprintf(detail, sizeof(detail), "UNCONFIRMED - %s", v.name);
        message = detail;
    } else if (v.pages > 1 && v.link != dial::Link::Ready) {
        snprintf(detail, sizeof(detail), "%s - %s", v.name, message);
        message = detail;
    } else if (v.online && v.online < v.total && !v.connecting) {
        snprintf(detail, sizeof(detail), "%s - %d/%d online", v.name, v.online, v.total);
        message = detail;
    }
    const bool pageChanged = !position || lastPage != v.position || lastCount != v.pages;
    const bool isMixed = v.mode == dial::Mode::Hue ? v.mixedColour :
                         v.mode == dial::Mode::Temperature ? v.mixedTemperature : v.mixedBrightness;
    const int sectors = v.mode == dial::Mode::Hue && v.mixedColour ? v.colourCount : 0;
    const bool swatchChanged = colourCount != sectors ||
        memcmp(colours, v.colours, sectors * sizeof(dial::Rgb)) != 0;
    const bool groupChanged = mixedPower != v.mixedPower || mixedValue != isMixed ||
        lastOn != v.onCount || lastOnline != v.online || swatchChanged;
    const bool labelChanged = !status || strcmp(lv_label_get_text(status), message) != 0;
    const bool presets = (v.device || v.local) && v.mode == dial::Mode::Presets;
    const auto *list = !presets ? nullptr : v.local ? &v.local->entries : &v.device->presets();
    const int index = !presets ? -1 : v.local ? v.local->selected() : v.device->selected();
    const int count = list ? int(list->size()) : 0;
    const auto *entry = count ? &(*list)[index < 0 ? 0 : index] : nullptr;
    const char *name = entry ? entry->name.c_str() : presets && v.device ? v.device->emptyMessage() : "";
    const int id = entry ? entry->id : -1;
    const bool selecting = presets && (v.local ? v.local->pending >= 0 : v.device->browsing());
    const bool sending = presets && (v.local ? !selecting && index >= 0 && v.local->applying : v.device->loading());
    const int skipped = v.local && index >= 0 && !selecting ? v.local->skipped : 0;
    const int total = v.local ? v.local->total : 0;
    const bool selectionChanged = presets && (!presetName || index != presetIndex ||
        id != presetId || count != presetCount || browsing != selecting || applying != sending ||
        skipped != presetSkipped || total != presetTotal || strcmp(lv_label_get_text(presetName), name) != 0);
    if (!pageChanged && !groupChanged && !labelChanged && !selectionChanged && link == v.link && mode == v.mode &&
        shown.on == next.on && shown.brightness == next.brightness && shown.cct == next.cct &&
        shown.segment == next.segment && shown.rgb.r == next.rgb.r &&
        shown.rgb.g == next.rgb.g && shown.rgb.b == next.rgb.b) return;
    const bool redrawRing = !title || selectionChanged || v.mode != mode ||
                            (mode == dial::Mode::Brightness &&
                             (shown.on != next.on || shown.brightness != next.brightness));
    if (!title) controls();
    if (pageChanged) {
        lastPage = v.position;
        lastCount = v.pages;
        lv_obj_update_flag(position, LV_OBJ_FLAG_HIDDEN, v.pages < 2);
        if (v.pages > 1) lv_label_set_text_fmt(position, "%d / %d", v.position, v.pages);
        if (v.direction) transition(v.direction);
    }
    link = v.link;
    mode = v.mode;
    mixedValue = isMixed;
    mixedPower = v.mixedPower;
    lastOn = v.onCount;
    lastOnline = v.online;
    if (swatchChanged) {
        colourCount = sectors;
        memcpy(colours, v.colours, sectors * sizeof(dial::Rgb));
        lv_obj_invalidate(swatch);
    }
    shown = next;
    presetCount = count;
    presetIndex = index;
    presetId = id;
    browsing = selecting;
    applying = sending;
    presetSkipped = skipped;
    presetTotal = total;
    const bool hue = mode == dial::Mode::Hue;
    const bool temperature = mode == dial::Mode::Temperature;
    const bool available = hue && shown.segment >= 0;
    lv_obj_update_flag(presetName, LV_OBJ_FLAG_HIDDEN, !presets);
    lv_obj_update_flag(swatch, LV_OBJ_FLAG_HIDDEN, !available);
    lv_obj_update_flag(marker, LV_OBJ_FLAG_HIDDEN, !available && !temperature);
    lv_obj_update_flag(value, LV_OBJ_FLAG_HIDDEN, available || presets);
    if (presets) {
        if (entry) lv_label_set_text_fmt(title, "PRESET %d", id);
        else lv_label_set_text(title, "PRESETS");
        if (strcmp(lv_label_get_text(presetName), name)) lv_label_set_text(presetName, name);
        if (applying) lv_label_set_text(power, "APPLYING");
        else if (skipped) lv_label_set_text_fmt(power, "%d/%d APPLIED", total - skipped, total);
        else if (index >= 0) lv_label_set_text_fmt(power, "%d / %d", index + 1, count);
        else lv_label_set_text(power, entry ? "TURN TO SELECT" : "");
    } else {
        const char *heading = temperature ? "WHITE TEMP" : hue ? (available ? "COLOUR" : "NO COLOUR") : "BRIGHTNESS";
        if (mixedValue) heading = temperature ? "MIXED TEMP" : hue ? "MIXED COLOUR" : "MIXED LEVELS";
        lv_label_set_text(title, heading);
        if (mixedPower) lv_label_set_text_fmt(power, "%d/%d ON", v.onCount, v.online);
        else if (temperature && shown.on) lv_label_set_text(power, "COOL WHITE");
        else lv_label_set_text(power, !shown.brightness ? "" : shown.on ? "ON" : "OFF");
    }
    lv_obj_set_style_text_color(title, lv_color_hex(mixedValue ? warning : muted), 0);
    if (available || temperature) {
        const int angle = temperature ? (220 + (280 * shown.cct + 127) / 255) % 360 : dial::hueOf(shown.rgb);
        if (temperature) lv_label_set_text_fmt(value, "%d%%", (shown.cct * 100 + 127) / 255);
        else lv_obj_set_style_bg_color(swatch, colour(shown.rgb), 0);
        lv_obj_align(marker, LV_ALIGN_CENTER, lv_trigo_sin(angle) * 104 / LV_TRIGO_SIN_MAX,
                     -lv_trigo_cos(angle) * 104 / LV_TRIGO_SIN_MAX);
    } else if (!presets) {
        char text[8] = "--";
        if (!hue && shown.brightness)
            snprintf(text, sizeof(text), "%d%%", shown.on ? dial::brightnessPercent(shown.brightness) : 0);
        lv_label_set_text(value, text);
    }
    lv_obj_set_style_text_color(power, lv_color_hex(browsing || mixedPower || skipped ? warning : shown.on ? accent : muted), 0);
    if (labelChanged) lv_label_set_text(status, message);
    lv_obj_set_style_text_color(status, lv_color_hex(link == dial::Link::Ready && !v.unconfirmed ? muted : warning), 0);
    if (redrawRing) lv_obj_invalidate(lv_screen_active());
}

}  // namespace ui
