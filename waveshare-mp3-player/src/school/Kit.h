#pragma once
#include "Theme.h"
#include "games/GameApi.h"
#include <lvgl.h>
#include <string>
#include <vector>

extern "C" {
extern const lv_font_t school_font_12, school_font_14, school_font_16, school_font_20;
}

namespace school {

constexpr int kWidth = games::kWidth, kHeight = games::kHeight;
constexpr int kKeypadHeight = 150;

enum class Ink : uint8_t { Normal, Muted, High, Danger };
lv_color_t color(Ink ink);

class Screen {
public:
    lv_obj_t *open(lv_obj_t *parent, bool scroll = false);
    void forget() { page_ = nullptr; }
    lv_obj_t *page() const { return page_; }
private:
    lv_obj_t *page_ = nullptr;
};

lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t background, int radius = 0);
lv_obj_t *text(lv_obj_t *parent, int x, int y, int w, const char *value, const lv_font_t *font = &school_font_14,
               Ink ink = Ink::Normal, lv_text_align_t align = LV_TEXT_ALIGN_LEFT);
lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, const char *caption, lv_event_cb_t clicked,
                 void *user = nullptr, bool primary = false);
void setText(lv_obj_t *label, const std::string &value);

struct MenuItem {
    std::string name, detail;
};
void menu(lv_obj_t *page, int y, const std::vector<MenuItem> &items, void (*choose)(int index));

class Keypad {
public:
    using Press = void (*)(const char *key);
    void open(lv_obj_t *parent, const char *const *map, Press press, const char *const *primary = nullptr,
              int height = kKeypadHeight);
    void change(const char *const *map, const char *const *primary = nullptr);
    void forget() { obj_ = nullptr; }
private:
    static void event(lv_event_t *e);
    lv_obj_t *obj_ = nullptr;
    Press press_ = nullptr;
};

extern const char *const kNumberKeys[];
extern const char *const kNumberPrimary[];

class Fields {
public:
    void open(lv_obj_t *parent, int y, int h, const std::vector<std::string> &labels, int columns,
              void (*picked)(int index));
    void set(int index, const std::string &value, Ink ink = Ink::Normal);
    void select(int index);
    int selected() const { return selected_; }
    int count() const { return int(cells_.size()); }
private:
    struct Cell {
        lv_obj_t *box, *value;
    };
    static void clicked(lv_event_t *e);
    std::vector<Cell> cells_;
    void (*picked_)(int) = nullptr;
    int selected_ = 0;
};

bool editText(std::string &value, const char *key, size_t most = 24);

}
