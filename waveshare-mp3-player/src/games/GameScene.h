#pragma once
#include "GameApi.h"
#include "Theme.h"
#include <algorithm>
#include <cstdlib>

namespace games {

struct Box {
    int x, y, w, h;

    bool hit(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
    Box facing(bool top) const {
        return top ? Box{kWidth - x - w, kHeight - y - h, w, h} : *this;
    }
    lv_area_t at(lv_point_t origin) const {
        return {origin.x + x, origin.y + y, origin.x + x + w - 1, origin.y + y + h - 1};
    }
};

struct Paint {
    lv_draw_ctx_t *ctx;
    lv_point_t origin;

    bool visible(Box box) const {
        const auto area = box.at(origin);
        const auto &clip = *ctx->clip_area;
        return area.x1 <= clip.x2 && area.x2 >= clip.x1 && area.y1 <= clip.y2 && area.y2 >= clip.y1;
    }

    void rect(Box box, uint32_t color, int radius = 0, uint32_t stroke = 0, int border = 0) const {
        if (!visible(box)) return;
        lv_draw_rect_dsc_t dsc;
        lv_draw_rect_dsc_init(&dsc);
        dsc.bg_color = lv_color_hex(color);
        dsc.radius = radius;
        dsc.border_color = lv_color_hex(stroke);
        dsc.border_width = border;
        const auto area = box.at(origin);
        lv_draw_rect(ctx, &dsc, &area);
    }

    void dot(int x, int y, int radius, uint32_t color, uint32_t stroke = 0, int border = 0) const {
        rect({x - radius, y - radius, radius * 2 + 1, radius * 2 + 1}, color, LV_RADIUS_CIRCLE, stroke, border);
    }

    void line(int x1, int y1, int x2, int y2, int width, uint32_t color) const {
        lv_draw_line_dsc_t dsc;
        lv_draw_line_dsc_init(&dsc);
        dsc.color = lv_color_hex(color);
        dsc.width = width;
        dsc.round_start = dsc.round_end = true;
        const lv_point_t a{origin.x + x1, origin.y + y1}, b{origin.x + x2, origin.y + y2};
        lv_draw_line(ctx, &dsc, &a, &b);
    }

    void mask(Box box, const uint8_t *alpha, uint32_t color) const {
        if (!visible(box)) return;
        lv_draw_img_dsc_t dsc;
        lv_draw_img_dsc_init(&dsc);
        dsc.recolor = lv_color_hex(color);
        const auto area = box.at(origin);
        ctx->draw_img_decoded(ctx, &dsc, &area, alpha, LV_IMG_CF_ALPHA_8BIT);
    }

    void text(Box box, const char *label, uint32_t color, bool top = false,
              const lv_font_t *font = &lv_font_montserrat_14) const {
        if (!visible(box)) return;
        lv_point_t size;
        lv_txt_get_size(&size, label, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const int x0 = box.x + (box.w - size.x) / 2;
        const int y0 = box.y + (box.h - font->line_height) / 2;
        if (!top) {
            lv_draw_label_dsc_t dsc;
            lv_draw_label_dsc_init(&dsc);
            dsc.font = font;
            dsc.color = lv_color_hex(color);
            const auto area = Box{x0, y0, size.x + 2, font->line_height}.at(origin);
            lv_draw_label(ctx, &dsc, &area, label, nullptr);
            return;
        }
        int x = 0;
        for (; *label; ++label) {
            lv_font_glyph_dsc_t glyph;
            if (!lv_font_get_glyph_dsc(font, &glyph, *label, label[1])) continue;
            const int w = glyph.box_w, h = glyph.box_h;
            const auto *bits = lv_font_get_glyph_bitmap(glyph.resolved_font, *label);
            if (bits && w && h && w <= 28 && h <= 28 && glyph.bpp == 4) {
                uint8_t alpha[28 * 28];
                for (int i = 0; i < w * h; ++i)
                    alpha[w * h - 1 - i] = 17 * ((bits[i / 2] >> (i % 2 ? 0 : 4)) & 15);
                const int y = font->line_height - font->base_line - h - glyph.ofs_y;
                mask({x0 + size.x - x - glyph.ofs_x - w, y0 + font->line_height - y - h, w, h}, alpha, color);
            }
            x += glyph.adv_w;
        }
    }
};

struct Scene {
    lv_obj_t *obj = nullptr;
    ui::Theme palette;
    using Draw = void (*)(const Paint &);
    using Tap = void (*)(int, int);
    Draw draw = nullptr;
    Tap tap = nullptr;

    static constexpr Box lower{0, kHeight - 32, kWidth, 32};
    static constexpr Box newButton{64, 206, 112, 34};
    static constexpr Box undoButton{79, 245, 82, 30};

    void open(lv_obj_t *parent, Draw render, Tap click) {
        palette = ui::theme;
        draw = render;
        tap = click;
        obj = lv_obj_create(parent);
        lv_obj_remove_style_all(obj);
        lv_obj_set_pos(obj, 0, 0);
        lv_obj_set_size(obj, kWidth, kHeight);
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(obj, event, LV_EVENT_ALL, this);
    }

    void close() {
        if (!obj) return;
        lv_obj_del(obj);
        obj = nullptr;
    }

    lv_point_t origin() const {
        lv_area_t bounds;
        lv_obj_get_coords(obj, &bounds);
        return {bounds.x1, bounds.y1};
    }

    void dirty(Box box = {0, 0, kWidth, kHeight}) const {
        auto area = box.at(origin());
        lv_obj_invalidate_area(obj, &area);
    }

    static Box statusLabel(bool controls) {
        return controls ? Box{56, kHeight - 26, 128, 22} : Box{16, kHeight - 26, 208, 22};
    }

    void statusDirty(bool controls = false) const {
        for (bool top : {false, true}) {
            dirty(Box{0, kHeight - 32, kWidth, 2}.facing(top));
            dirty(statusLabel(controls).facing(top));
        }
    }

    void button(const Paint &p, Box box, const char *caption, bool top, bool primary = false) const {
        box = box.facing(top);
        p.rect(box, primary ? palette.accentDown : palette.panelHi, 8);
        p.text(box, caption, palette.ink, top, &lv_font_montserrat_12);
    }

    void modal(const Paint &p, const char *bottom, const char *topLine, const char *detail, bool undo = false, const char *topDetail = nullptr) const {
        p.rect({0, 0, kWidth, kHeight}, palette.body);
        p.rect({12, 12, 216, 270}, palette.panel, 16, palette.line, 1);
        p.rect({40, 146, 160, 2}, palette.line);
        for (bool top : {false, true}) {
            p.text(Box{12, 158, 216, 26}.facing(top), top ? topLine : bottom, palette.ink, top,
                   &lv_font_montserrat_20);
            p.text(Box{12, 183, 216, 20}.facing(top), top && topDetail ? topDetail : detail, palette.hi, top, &lv_font_montserrat_12);
            button(p, newButton, "New game", top, true);
            if (undo) button(p, undoButton, "Undo", top);
        }
    }

    void bar(const Paint &p, const char *caption, bool top, bool active, bool undo = false) const {
        p.rect(lower.facing(top), palette.panel);
        p.rect(Box{0, kHeight - 32, kWidth, 2}.facing(top), active ? palette.hi : palette.line);
        p.text(statusLabel(undo).facing(top), caption, active ? palette.ink : palette.hi, top);
        if (undo) {
            button(p, {5, kHeight - 30, 49, 28}, "Undo", top);
            button(p, {186, kHeight - 30, 49, 28}, "New", top);
        }
    }

    static bool either(Box box, int x, int y) {
        return box.hit(x, y) || box.facing(true).hit(x, y);
    }

private:
    static void event(lv_event_t *e) {
        auto &s = *static_cast<Scene *>(lv_event_get_user_data(e));
        const auto code = lv_event_get_code(e);
        if (code == LV_EVENT_DRAW_MAIN) {
            s.draw({lv_event_get_draw_ctx(e), s.origin()});
        } else if (code == LV_EVENT_CLICKED && lv_indev_get_act()) {
            lv_point_t pt;
            lv_indev_get_point(lv_indev_get_act(), &pt);
            const auto base = s.origin();
            s.tap(pt.x - base.x, pt.y - base.y);
        }
    }
};

}

