#pragma once
#include <stdint.h>

namespace games {

struct Swipe {
    enum class Dir : uint8_t { None = 0, Up, Right, Down, Left };

    static constexpr int kDragMin = 12;
    static constexpr int kDiagMax = 24;
    static constexpr int kReleaseMin = 7;

    bool continuous = false;
    bool active = false;
    int anchorX = 0;
    int anchorY = 0;

    static int absInt(int v) { return v < 0 ? -v : v; }

    static Dir pickDir(int dx, int dy, int adx, int ady) {
        if (adx >= ady) return dx >= 0 ? Dir::Right : Dir::Left;
        return dy >= 0 ? Dir::Down : Dir::Up;
    }

    void press(int x, int y) {
        active = true;
        anchorX = x;
        anchorY = y;
    }

    void reanchor(int x, int y) {
        active = true;
        anchorX = x;
        anchorY = y;
    }

    void cancel() {
        active = false;
    }

    Dir move(int x, int y) {
        if (!active) return Dir::None;
        int dx = x - anchorX;
        int dy = y - anchorY;
        int adx = absInt(dx);
        int ady = absInt(dy);
        int major = adx >= ady ? adx : ady;
        int minor = adx >= ady ? ady : adx;
        if (major < kDragMin) return Dir::None;
        if (minor * 5 >= major * 4 && major < kDiagMax) return Dir::None;
        Dir d = pickDir(dx, dy, adx, ady);
        if (continuous) {
            anchorX = x;
            anchorY = y;
        } else {
            active = false;
        }
        return d;
    }

    Dir release(int x, int y) {
        if (!active) return Dir::None;
        active = false;
        int dx = x - anchorX;
        int dy = y - anchorY;
        int adx = absInt(dx);
        int ady = absInt(dy);
        int major = adx >= ady ? adx : ady;
        if (major < kReleaseMin) return Dir::None;
        return pickDir(dx, dy, adx, ady);
    }
};

}
