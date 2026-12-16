#include "Kit.h"
#include <string.h>

namespace school {
namespace {

lv_color_t hex(uint32_t value) { return lv_color_hex(value); }

void plain(lv_obj_t *obj, int x, int y, int w, int h) {
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
}

}

lv_color_t color(Ink ink) {
    const auto &c = ui::theme;
    return hex(ink == Ink::Normal ? c.ink : ink == Ink::Muted ? c.muted : ink == Ink::High ? c.hi : c.danger);
}

lv_obj_t *Screen::open(lv_obj_t *parent, bool scroll) {
    if (page_) {
        lv_obj_add_flag(page_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_parent(page_, lv_layer_top());
        lv_obj_del_async(page_);
        if (lv_indev_get_act()) lv_indev_wait_release(lv_indev_get_act());
    }
    page_ = panel(parent, 0, 0, kWidth, kHeight, ui::theme.body);
    if (scroll) {
        lv_obj_add_flag(page_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(page_, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(page_, LV_SCROLLBAR_MODE_ACTIVE);
        lv_obj_set_style_width(page_, 4, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(page_, hex(ui::theme.hi), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(page_, LV_OPA_60, LV_PART_SCROLLBAR);
    }
    return page_;
}

lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t background, int radius) {
    lv_obj_t *obj = lv_obj_create(parent);
    plain(obj, x, y, w, h);
    lv_obj_set_style_bg_color(obj, hex(background), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

lv_obj_t *text(lv_obj_t *parent, int x, int y, int w, const char *value, const lv_font_t *font, Ink ink,
               lv_text_align_t align) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, w);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color(ink), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_label_set_text(label, value);
    return label;
}

lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, const char *caption, lv_event_cb_t clicked, void *user,
                 bool primary) {
    lv_obj_t *obj = panel(parent, x, y, w, h, primary ? ui::theme.accent : ui::theme.panelHi, 10);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(obj, hex(primary ? ui::theme.accentDown : ui::theme.line), LV_STATE_PRESSED);
    if (clicked) lv_obj_add_event_cb(obj, clicked, LV_EVENT_CLICKED, user);
    lv_obj_t *label = text(obj, 0, 0, w - 6, caption, &school_font_14, Ink::Normal, LV_TEXT_ALIGN_CENTER);
    lv_obj_center(label);
    return obj;
}

void setText(lv_obj_t *label, const std::string &value) {
    if (strcmp(lv_label_get_text(label), value.c_str())) lv_label_set_text(label, value.c_str());
}

void menu(lv_obj_t *page, int y, const std::vector<MenuItem> &items, void (*choose)(int)) {
    constexpr int kRow = 44;
    for (size_t i = 0; i < items.size(); ++i) {
        lv_obj_t *row = panel(page, 8, y + int(i) * (kRow + 5), kWidth - 16, kRow, ui::theme.panel, 10);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(row, hex(ui::theme.panelHi), LV_STATE_PRESSED);
        lv_obj_set_user_data(row, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_add_event_cb(row, [](lv_event_t *e) {
            const auto pick = reinterpret_cast<void (*)(int)>(lv_event_get_user_data(e));
            pick(int(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_current_target(e)))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(choose));
        const bool detail = !items[i].detail.empty();
        lv_obj_t *name = text(row, 12, detail ? 6 : 14, kWidth - 40, items[i].name.c_str());
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_height(name, school_font_14.line_height);
        if (!detail) continue;
        lv_obj_t *more = text(row, 12, 24, kWidth - 40, items[i].detail.c_str(), &school_font_12, Ink::Muted);
        lv_label_set_long_mode(more, LV_LABEL_LONG_DOT);
        lv_obj_set_height(more, school_font_12.line_height);
    }
    panel(page, 0, y + int(items.size()) * (kRow + 5), 1, 4, ui::theme.body);
}

const char *const kNumberKeys[] = {"7", "8", "9", LV_SYMBOL_BACKSPACE, "\n", "4", "5", "6", "√", "\n", "1", "2", "3",
                                   "π", "\n", "0", ".", "−", "/", "\n", "Next", "Solve", ""};
const char *const kNumberPrimary[] = {"Solve", ""};

void Keypad::open(lv_obj_t *parent, const char *const *map, Press press, const char *const *primary, int height) {
    press_ = press;
    obj_ = lv_btnmatrix_create(parent);
    plain(obj_, 0, kHeight - height, kWidth, height);
    lv_obj_set_style_bg_color(obj_, hex(ui::theme.body), 0);
    lv_obj_set_style_bg_opa(obj_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(obj_, 4, 0);
    lv_obj_set_style_pad_gap(obj_, 4, 0);
    for (const lv_state_t state : {LV_STATE_DEFAULT, LV_STATE_CHECKED, LV_STATE_PRESSED}) {
        const uint32_t fill = state == LV_STATE_DEFAULT ? ui::theme.panelHi : state == LV_STATE_CHECKED ? ui::theme.accent
                                                                                                    : ui::theme.accentDown;
        lv_obj_set_style_bg_color(obj_, hex(fill), LV_PART_ITEMS | state);
    }
    lv_obj_set_style_bg_opa(obj_, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(obj_, 7, LV_PART_ITEMS);
    lv_obj_set_style_text_font(obj_, &school_font_16, LV_PART_ITEMS);
    lv_obj_set_style_text_color(obj_, color(Ink::Normal), LV_PART_ITEMS);
    change(map, primary);
    lv_obj_add_event_cb(obj_, event, LV_EVENT_VALUE_CHANGED, this);
}

void Keypad::change(const char *const *map, const char *const *primary) {
    lv_btnmatrix_set_map(obj_, const_cast<const char **>(map));
    lv_btnmatrix_clear_btn_ctrl_all(obj_, LV_BTNMATRIX_CTRL_CHECKED);
    uint16_t id = 0;
    for (int i = 0; map[i][0]; ++i) {
        if (!strcmp(map[i], "\n")) continue;
        if (strcmp(map[i], LV_SYMBOL_BACKSPACE)) lv_btnmatrix_set_btn_ctrl(obj_, id, LV_BTNMATRIX_CTRL_NO_REPEAT | LV_BTNMATRIX_CTRL_CLICK_TRIG);
        if (!strcmp(map[i], "space")) lv_btnmatrix_set_btn_width(obj_, id, 3);
        for (int k = 0; primary && primary[k][0]; ++k)
            if (!strcmp(map[i], primary[k])) lv_btnmatrix_set_btn_ctrl(obj_, id, LV_BTNMATRIX_CTRL_CHECKED);
        ++id;
    }
}

void Keypad::event(lv_event_t *e) {
    auto &self = *static_cast<Keypad *>(lv_event_get_user_data(e));
    const uint16_t id = lv_btnmatrix_get_selected_btn(self.obj_);
    const char *key = id == LV_BTNMATRIX_BTN_NONE ? nullptr : lv_btnmatrix_get_btn_text(self.obj_, id);
    if (key && self.press_) self.press_(key);
}

void Fields::open(lv_obj_t *parent, int y, int h, const std::vector<std::string> &labels, int columns,
                  void (*picked)(int)) {
    constexpr int kCell = 32, kGap = 4;
    cells_.clear();
    picked_ = picked;
    selected_ = 0;
    lv_obj_t *area = panel(parent, 0, y, kWidth, h, ui::theme.body);
    lv_obj_add_flag(area, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(area, LV_DIR_VER);
    const int rows = (int(labels.size()) + columns - 1) / columns;
    lv_obj_set_scrollbar_mode(area, rows * (kCell + kGap) - kGap > h ? LV_SCROLLBAR_MODE_ON : LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_width(area, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(area, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(area, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(area, hex(ui::theme.hi), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(area, LV_OPA_60, LV_PART_SCROLLBAR);
    const int width = (kWidth - 16 - (columns - 1) * kGap) / columns;
    for (size_t i = 0; i < labels.size(); ++i) {
        if (labels[i].empty()) {
            cells_.push_back({nullptr, nullptr});
            continue;
        }
        const int column = int(i) % columns, row = int(i) / columns;
        lv_obj_t *cell = panel(area, 8 + column * (width + kGap), row * (kCell + kGap), width, kCell, ui::theme.panel, 8);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_outline_color(cell, hex(ui::theme.accent), 0);
        lv_obj_set_style_outline_pad(cell, -2, 0);
        lv_obj_set_user_data(cell, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_add_event_cb(cell, clicked, LV_EVENT_CLICKED, this);
        const int labelWidth = columns == 1 ? 118 : columns == 2 ? 44 : 22;
        text(cell, 8, 9, labelWidth, labels[i].c_str(), &school_font_12, Ink::Muted);
        lv_obj_t *value = text(cell, 8 + labelWidth, 8, width - labelWidth - 16, "", &school_font_14, Ink::Normal,
                               LV_TEXT_ALIGN_RIGHT);
        lv_label_set_long_mode(value, LV_LABEL_LONG_CLIP);
        lv_obj_set_height(value, school_font_14.line_height);
        cells_.push_back({cell, value});
    }
    select(0);
}

void Fields::set(int index, const std::string &value, Ink ink) {
    if (index < 0 || index >= count() || !cells_[index].box) return;
    setText(cells_[index].value, value);
    lv_obj_set_style_text_color(cells_[index].value, color(ink), 0);
}

void Fields::select(int index) {
    if (index < 0 || index >= count() || !cells_[index].box) return;
    lv_obj_set_style_outline_width(cells_[selected_].box, 0, 0);
    selected_ = index;
    lv_obj_set_style_outline_width(cells_[index].box, 2, 0);
    lv_obj_scroll_to_view(cells_[index].box, LV_ANIM_OFF);
}

void Fields::clicked(lv_event_t *e) {
    auto &self = *static_cast<Fields *>(lv_event_get_user_data(e));
    const int index = int(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_current_target(e))));
    self.select(index);
    if (self.picked_) self.picked_(index);
}

bool editText(std::string &value, const char *key, size_t most) {
    if (!strcmp(key, LV_SYMBOL_BACKSPACE)) {
        while (!value.empty() && (uint8_t(value.back()) & 0xC0) == 0x80) value.pop_back();
        if (!value.empty()) value.pop_back();
        return true;
    }
    if (value.size() + strlen(key) > most) return false;
    value += key;
    return true;
}

}
