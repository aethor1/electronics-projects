#pragma once
#include <lvgl.h>
#include <stddef.h>
#include <stdint.h>

namespace games {

struct App {
    const char *id;
    const char *name;
    const char *players;
    void (*open)(lv_obj_t *parent);
    void (*close)();
    bool school = false;
};

extern const App kApps[];
extern const size_t kAppCount;

constexpr int kWidth = 240;
constexpr int kHeight = 294;

struct Host {
    uint32_t (*loadBest)(const char *id);
    void (*saveBest)(const char *id, uint32_t value);
    size_t (*touchPoints)(lv_point_t *out, size_t max);
    uint32_t (*random)();
};

extern Host host;

}
