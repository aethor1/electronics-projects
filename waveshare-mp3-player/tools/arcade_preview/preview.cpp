#include <lvgl.h>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "Theme.h"
#include "games/GameApi.h"

namespace games { extern const App kFlapApp; }
using games::kFlapApp;
namespace games { extern const App kSnakeApp; }
using games::kSnakeApp;
namespace games { extern const App kMergeApp; }
using games::kMergeApp;

namespace ui {
Theme theme;
}

namespace games {
Host host{};
}

static uint32_t simMillis = 0;
extern "C" uint32_t millis(void) { return simMillis; }

static uint8_t frame[240 * 320 * 3];
static lv_color_t drawPixels[240 * 320];
static std::string outDir;
static std::map<std::string, uint32_t> bestStore;
static uint32_t rngState = 0x13572468u;

static bool touchDown = false;
static lv_point_t touchPt{0, 0};
static bool measureFlush = false;
static uint64_t flushPixelsTotal = 0;
static uint64_t flushFramePixels = 0;
static uint64_t flushPeakPixels = 0;
static uint32_t flushFrameCount = 0;

static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels) {
    int w = area->x2 - area->x1 + 1;
    int h = area->y2 - area->y1 + 1;
    if (w > 0 && h > 0) flushFramePixels += uint64_t(w) * uint64_t(h);
    for (int y = area->y1; y <= area->y2; ++y) {
        for (int x = area->x1; x <= area->x2; ++x) {
            uint32_t c = lv_color_to32(*pixels++);
            uint8_t *out = frame + (y * 240 + x) * 3;
            out[0] = uint8_t((c >> 16) & 0xFF);
            out[1] = uint8_t((c >> 8) & 0xFF);
            out[2] = uint8_t(c & 0xFF);
        }
    }
    lv_disp_flush_ready(driver);
}

static void readTouch(lv_indev_drv_t *, lv_indev_data_t *data) {
    data->state = touchDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->point = touchPt;
}

static void advanceMs(uint32_t ms) {
    uint32_t end = simMillis + ms;
    while (simMillis < end) {
        simMillis += 10;
        flushFramePixels = 0;
        lv_timer_handler();
        if (measureFlush && flushFramePixels > 0) {
            flushPixelsTotal += flushFramePixels;
            ++flushFrameCount;
            if (flushFramePixels > flushPeakPixels) flushPeakPixels = flushFramePixels;
        }
    }
}

static void tap(int x, int y) {
    touchPt.x = lv_coord_t(x);
    touchPt.y = lv_coord_t(y);
    touchDown = true;
    advanceMs(30);
    touchDown = false;
    advanceMs(30);
}

static void swipe(int x1, int y1, int x2, int y2) {
    touchPt.x = lv_coord_t(x1);
    touchPt.y = lv_coord_t(y1);
    touchDown = true;
    advanceMs(20);
    for (int i = 1; i <= 4; ++i) {
        touchPt.x = lv_coord_t(x1 + (x2 - x1) * i / 4);
        touchPt.y = lv_coord_t(y1 + (y2 - y1) * i / 4);
        advanceMs(20);
    }
    touchDown = false;
    advanceMs(30);
}

static void shot(const char *name) {
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(nullptr);
    std::string path = outDir + "/" + name + ".rgb";
    FILE *f = fopen(path.c_str(), "wb");
    if (!f || fwrite(frame, 1, sizeof(frame), f) != sizeof(frame)) {
        perror(path.c_str());
        exit(1);
    }
    fclose(f);
    printf("shot %s\n", name);
}

static size_t heapUsed() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return m.total_size - m.free_size;
}

static uint32_t hostLoadBest(const char *id) {
    auto it = bestStore.find(id ? id : "");
    return it == bestStore.end() ? 0 : it->second;
}

static void hostSaveBest(const char *id, uint32_t val) {
    if (id) bestStore[id] = val;
}

static uint32_t hostRandom() {
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
}

static lv_obj_t *headerLabel = nullptr;

static void buildShell() {
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(ui::theme.body), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hdr = lv_obj_create(scr);
    lv_obj_remove_style_all(hdr);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_size(hdr, 240, 26);
    lv_obj_set_style_bg_color(hdr, lv_color_hex(ui::theme.body), 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);

    lv_obj_t *back = lv_label_create(hdr);
    lv_label_set_text(back, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(back, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(back, lv_color_hex(ui::theme.hi), 0);
    lv_obj_set_pos(back, 10, 5);

    headerLabel = lv_label_create(hdr);
    lv_label_set_text(headerLabel, "APPS");
    lv_obj_set_style_text_font(headerLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(headerLabel, lv_color_hex(ui::theme.hi), 0);
    lv_obj_set_pos(headerLabel, 34, 5);

    lv_obj_t *line = lv_obj_create(scr);
    lv_obj_remove_style_all(line);
    lv_obj_set_pos(line, 0, 25);
    lv_obj_set_size(line, 240, 1);
    lv_obj_set_style_bg_color(line, lv_color_hex(ui::theme.line), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
}

static lv_obj_t *openGameContainer(const games::App &app) {
    lv_label_set_text(headerLabel, app.name);
    lv_obj_t *c = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(c);
    lv_obj_set_pos(c, 0, 26);
    lv_obj_set_size(c, games::kWidth, games::kHeight);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    app.open(c);
    advanceMs(30);
    return c;
}

static void closeGameContainer(const games::App &app, lv_obj_t *c) {
    app.close();
    lv_obj_del(c);
    advanceMs(20);
}

static void checkLeak(const games::App &app) {
    lv_obj_t *c = openGameContainer(app);
    advanceMs(60);
    closeGameContainer(app, c);
    size_t baseline = heapUsed();
    size_t peak = baseline;

    for (int i = 0; i < 50; ++i) {
        c = openGameContainer(app);
        size_t cur = heapUsed();
        if (cur > peak) peak = cur;
        advanceMs(60);
        closeGameContainer(app, c);
    }
    size_t after = heapUsed();
    printf("leak_check %s baseline=%zu after50=%zu delta=%ld peak=%zu\n",
           app.id, baseline, after, long(after) - long(baseline), peak);
    if (after > baseline) {
        fprintf(stderr, "LEAK DETECTED in %s: %ld bytes\n", app.id, long(after) - long(baseline));
        exit(2);
    }
}

int main(int argc, char **argv) {
    outDir = argc > 1 ? argv[1] : ".";
    lv_init();
    static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, drawPixels, nullptr, 240 * 320);
    static lv_disp_drv_t display;
    lv_disp_drv_init(&display);
    display.hor_res = 240;
    display.ver_res = 320;
    display.draw_buf = &buffer;
    display.flush_cb = flush;
    lv_disp_t *disp = lv_disp_drv_register(&display);
    lv_disp_set_theme(disp, lv_theme_default_init(disp, lv_color_hex(0x7C2DF2), lv_color_hex(0xC9A6FF), true, &lv_font_montserrat_14));

    static lv_indev_drv_t indev;
    lv_indev_drv_init(&indev);
    indev.type = LV_INDEV_TYPE_POINTER;
    indev.read_cb = readTouch;
    lv_indev_drv_register(&indev);

    buildShell();

    games::host = {};
    for (const games::App *app : {&kFlapApp, &kSnakeApp, &kMergeApp}) {
        lv_obj_t *c = openGameContainer(*app);
        advanceMs(100);
        closeGameContainer(*app, c);
    }
    printf("null_host_check ok\n");

    games::host.loadBest = hostLoadBest;
    games::host.saveBest = hostSaveBest;
    games::host.random = hostRandom;

    {
        rngState = 0x11223344u;
        lv_obj_t *c = openGameContainer(kFlapApp);
        shot("1-flap-start");
        tap(120, 150);
        flushPixelsTotal = 0;
        flushPeakPixels = 0;
        flushFrameCount = 0;
        measureFlush = true;
        for (int i = 0; i < 5; ++i) {
            advanceMs(450);
            tap(120, 180);
        }
        advanceMs(220);
        measureFlush = false;
        printf("flap_redraw frames=%u avg_px=%llu peak_px=%llu\n",
               unsigned(flushFrameCount),
               (unsigned long long)(flushFrameCount ? flushPixelsTotal / flushFrameCount : 0),
               (unsigned long long)flushPeakPixels);
        static uint8_t incrementalCopy[sizeof(frame)];
        memcpy(incrementalCopy, frame, sizeof(frame));
        shot("2-flap-mid");
        int diffPx = 0;
        for (size_t i = 0; i < sizeof(frame); i += 3) {
            if (incrementalCopy[i] != frame[i] ||
                incrementalCopy[i + 1] != frame[i + 1] ||
                incrementalCopy[i + 2] != frame[i + 2]) {
                ++diffPx;
            }
        }
        printf("flap_incremental_diff_px=%d\n", diffPx);
        if (diffPx != 0) {
            fprintf(stderr, "Flappy Note incremental redraw mismatch: %d pixels\n", diffPx);
            exit(3);
        }
        advanceMs(2500);
        shot("3-flap-over");
        tap(120, 218);
        advanceMs(60);
        closeGameContainer(kFlapApp, c);
    }

    {
        rngState = 0x55667788u;
        lv_obj_t *c = openGameContainer(kSnakeApp);
        shot("4-snake-start");
        swipe(190, 44, 190, 84);
        advanceMs(820);
        swipe(120, 44, 60, 44);
        advanceMs(960);
        swipe(120, 200, 120, 140);
        advanceMs(500);
        shot("5-snake-mid");
        advanceMs(3500);
        shot("6-snake-over");
        tap(120, 218);
        advanceMs(60);
        closeGameContainer(kSnakeApp, c);
    }

    {
        rngState = 0x99AABBCCu;
        lv_obj_t *c = openGameContainer(kMergeApp);
        shot("7-merge-start");
        for (int i = 0; i < 18; ++i) {
            if (i % 4 == 0) swipe(180, 180, 60, 180);
            else if (i % 4 == 1) swipe(120, 120, 120, 240);
            else if (i % 4 == 2) swipe(60, 180, 180, 180);
            else swipe(120, 240, 120, 120);
        }
        shot("8-merge-mid");
        for (int i = 0; i < 160; ++i) {
            int d = i % 4;
            if (d == 0) swipe(180, 180, 60, 180);
            else if (d == 1) swipe(120, 120, 120, 240);
            else if (d == 2) swipe(60, 180, 180, 180);
            else swipe(120, 240, 120, 120);
        }
        shot("9-merge-over");
        closeGameContainer(kMergeApp, c);
    }

    checkLeak(kFlapApp);
    checkLeak(kSnakeApp);
    checkLeak(kMergeApp);

    printf("best_saved flappy=%u snake=%u merge=%u\n",
           unsigned(hostLoadBest("flappy")),
           unsigned(hostLoadBest("snake")),
           unsigned(hostLoadBest("merge")));
    return 0;
}
