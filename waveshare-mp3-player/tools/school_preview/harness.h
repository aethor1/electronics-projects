#pragma once
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include "school/Kit.h"

namespace ui { Theme theme; }
namespace games { Host host{}; }

static uint32_t simMillis = 0;
extern "C" uint32_t millis(void) { return simMillis; }

static uint8_t frame[240 * 320 * 3];
static lv_color_t drawPixels[240 * 320];
static std::string outDir;
static bool touchDown = false;
static lv_point_t touchPt{0, 0};
static lv_obj_t *headerLabel = nullptr;
static std::map<std::string, std::string> files;
static int failures = 0;

static void expect(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels) {
    for (int y = area->y1; y <= area->y2; ++y)
        for (int x = area->x1; x <= area->x2; ++x) {
            const uint32_t c = lv_color_to32(*pixels++);
            uint8_t *out = frame + (y * 240 + x) * 3;
            out[0] = uint8_t(c >> 16); out[1] = uint8_t(c >> 8); out[2] = uint8_t(c);
        }
    lv_disp_flush_ready(driver);
}

static void run(uint32_t ms) {
    for (const uint32_t end = simMillis + ms; simMillis < end;) { simMillis += 10; lv_timer_handler(); }
}

static void tap(int x, int y) {
    touchPt = {lv_coord_t(x), lv_coord_t(y)};
    touchDown = true; run(40);
    touchDown = false; run(60);
}

static void drag(int x, int y1, int y2) {
    touchPt = {lv_coord_t(x), lv_coord_t(y1)};
    touchDown = true; run(30);
    for (int i = 1; i <= 8; ++i) { touchPt.y = lv_coord_t(y1 + (y2 - y1) * i / 8); run(20); }
    touchDown = false; run(600);
}

static void shot(const char *name) {
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(nullptr);
    const std::string path = outDir + "/" + name + ".rgb";
    FILE *f = fopen(path.c_str(), "wb");
    if (!f || fwrite(frame, 1, sizeof(frame), f) != sizeof(frame)) { perror(path.c_str()); exit(1); }
    fclose(f);
}

static lv_obj_t *labelWith(lv_obj_t *obj, const std::string &value) {
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return nullptr;
    if (lv_obj_check_type(obj, &lv_label_class) && value == lv_label_get_text(obj)) return obj;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); ++i)
        if (lv_obj_t *found = labelWith(lv_obj_get_child(obj, i), value)) return found;
    return nullptr;
}

static bool shows(const char *value) { return labelWith(lv_scr_act(), value) != nullptr; }

static bool tapText(const char *value) {
    lv_obj_t *label = labelWith(lv_scr_act(), value);
    if (!label) { printf("FAIL no text \"%s\" on screen\n", value); ++failures; return false; }
    lv_obj_scroll_to_view_recursive(label, LV_ANIM_OFF);
    run(20);
    lv_area_t a;
    lv_obj_get_coords(label, &a);
    tap((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    return true;
}

static lv_obj_t *findKeypad(lv_obj_t *obj) {
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return nullptr;
    if (lv_obj_check_type(obj, &lv_btnmatrix_class)) return obj;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); ++i)
        if (lv_obj_t *found = findKeypad(lv_obj_get_child(obj, i))) return found;
    return nullptr;
}

static bool key(const char *name) {
    lv_obj_t *pad = findKeypad(lv_scr_act());
    auto *m = reinterpret_cast<lv_btnmatrix_t *>(pad);
    for (uint16_t i = 0; pad && i < m->btn_cnt; ++i) {
        if (std::string(lv_btnmatrix_get_btn_text(pad, i)) != name) continue;
        lv_area_t a;
        lv_obj_get_coords(pad, &a);
        const lv_area_t &b = m->button_areas[i];
        tap(a.x1 + (b.x1 + b.x2) / 2, a.y1 + (b.y1 + b.y2) / 2);
        return true;
    }
    printf("FAIL no key \"%s\"\n", name); ++failures;
    return false;
}

static void keys(std::initializer_list<const char *> names) { for (const char *name : names) key(name); }

static size_t heapUsed() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return m.total_size - m.free_size;
}

static lv_obj_t *openApp(const games::App &app) {
    lv_label_set_text(headerLabel, app.name);
    lv_obj_t *c = school::panel(lv_scr_act(), 0, 26, games::kWidth, games::kHeight, ui::theme.body);
    app.open(c);
    run(40);
    return c;
}

static void closeApp(const games::App &app, lv_obj_t *c) {
    app.close();
    lv_obj_del(c);
    run(40);
}

static void checkLeak(const games::App &app) {
    closeApp(app, openApp(app));
    const size_t before = heapUsed();
    size_t peak = before;
    for (int i = 0; i < 30; ++i) {
        lv_obj_t *c = openApp(app);
        if (heapUsed() > peak) peak = heapUsed();
        closeApp(app, c);
    }
    printf("heap %s before=%zu after=%zu peak=%zu\n", app.id, before, heapUsed(), peak);
    expect(heapUsed() <= before, "no memory leak");
}

static void start(int argc, char **argv) {
    outDir = argc > 1 ? argv[1] : ".";
    lv_init();
    static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, drawPixels, nullptr, 240 * 320);
    static lv_disp_drv_t display;
    lv_disp_drv_init(&display);
    display.hor_res = 240; display.ver_res = 320;
    display.draw_buf = &buffer; display.flush_cb = flush;
    lv_disp_t *disp = lv_disp_drv_register(&display);
    lv_disp_set_theme(disp, lv_theme_default_init(disp, lv_color_hex(ui::theme.accent), lv_color_hex(ui::theme.hi), true, &lv_font_montserrat_14));
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.scroll_limit = 7;
    input.read_cb = [](lv_indev_drv_t *, lv_indev_data_t *data) {
        data->state = touchDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        data->point = touchPt;
    };
    lv_indev_drv_register(&input);
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(ui::theme.body), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    school::text(scr, 14, 4, 20, LV_SYMBOL_LEFT, &lv_font_montserrat_16, school::Ink::High);
    headerLabel = school::text(scr, 50, 4, 180, "", &lv_font_montserrat_16, school::Ink::High);
    school::panel(scr, 0, 25, 240, 1, ui::theme.line);
    games::host.setTitle = [](const char *title) { lv_label_set_text(headerLabel, title); };
    games::host.random = []() -> uint32_t { static uint32_t s = 0x13572468u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; };
    games::host.listFiles = [](const char *folder) {
        std::vector<std::string> out;
        const std::string root = std::string(folder) + "/";
        for (const auto &f : files)
            if (!f.first.compare(0, root.size(), root) && f.first.find('/', root.size()) == std::string::npos)
                out.push_back(f.first.substr(root.size()));
        return out;
    };
    games::host.readFile = [](const char *path, std::string &out, size_t most) {
        const auto found = files.find(path);
        if (found == files.end() || found->second.size() > most) return false;
        out = found->second;
        return true;
    };
    games::host.writeFile = [](const char *path, const std::string &value) { files[path] = value; return true; };
}
