#pragma once
#include <stddef.h>
#include <stdint.h>

namespace player {

struct TouchPoint { int16_t x, y; };
struct TouchSample {
    uint32_t at = 0;
    uint8_t count = 0;
    TouchPoint points[5] = {};
};

class TouchFilter {
public:
    explicit TouchFilter(uint32_t holdMs) : holdMs_(holdMs) {}
    bool down() const { return down_; }
    bool update(const uint16_t *x, const uint16_t *y, size_t count, uint32_t now, TouchSample &out) {
        if (count) {
            down_ = true;
            seenAt_ = now;
            out.at = now;
            out.count = uint8_t(count < 5 ? count : 5);
            for (size_t i = 0; i < out.count; ++i) out.points[i] = {clamp(x[i], 239), clamp(y[i], 319)};
            return true;
        }
        if (!down_ || uint32_t(now - seenAt_) < holdMs_) return false;
        down_ = false;
        out.at = now;
        out.count = 0;
        return true;
    }
private:
    static int16_t clamp(uint16_t value, uint16_t most) { return int16_t(value < most ? value : most); }
    uint32_t holdMs_, seenAt_ = 0;
    bool down_ = false;
};

}
