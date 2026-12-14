#pragma once
#include <stdint.h>

namespace player {

enum class ButtonEvent : uint8_t { None, Single, Double, Long };

struct ButtonTiming {
    uint32_t debounceMs;
    uint32_t doubleGapMs;
    uint32_t longMs;
    uint32_t repeatMs = 0;
};

class ButtonGesture {
public:
    explicit ButtonGesture(ButtonTiming timing, bool reportSingleImmediately = false, bool startArmed = true)
        : t_(timing), immediate_(reportSingleImmediately), armed_(startArmed) {}

    ButtonEvent update(bool pressedRaw, uint32_t now) {
        if (!armed_) {
            if (!pressedRaw) {
                armed_ = true;
                raw_ = false;
                stable_ = false;
                rawSince_ = now;
            }
            return ButtonEvent::None;
        }
        if (pressedRaw != raw_) { raw_ = pressedRaw; rawSince_ = now; }
        if (raw_ != stable_ && uint32_t(now - rawSince_) >= t_.debounceMs) {
            stable_ = raw_;
            return stable_ ? onPress(now) : onRelease(now);
        }
        if (stable_ && !longFired_ && uint32_t(now - pressedAt_) >= t_.longMs) {
            longFired_ = true;
            lastRepeatAt_ = now;
            clicks_ = 0;
            return ButtonEvent::Long;
        }
        if (stable_ && longFired_ && t_.repeatMs > 0 && uint32_t(now - lastRepeatAt_) >= t_.repeatMs) {
            lastRepeatAt_ = now;
            return ButtonEvent::Long;
        }
        if (!stable_ && clicks_ == 1 && uint32_t(now - releasedAt_) > t_.doubleGapMs) {
            clicks_ = 0;
            return ButtonEvent::Single;
        }
        return ButtonEvent::None;
    }

    bool pending() const { return armed_ && (raw_ != stable_ || stable_ || clicks_ != 0); }
    bool armed() const { return armed_; }

private:
    ButtonEvent onPress(uint32_t now) {
        pressedAt_ = now;
        longFired_ = false;
        return ButtonEvent::None;
    }
    ButtonEvent onRelease(uint32_t now) {
        releasedAt_ = now;
        if (longFired_) { longFired_ = false; return ButtonEvent::None; }
        if (immediate_) return ButtonEvent::Single;
        if (++clicks_ >= 2) { clicks_ = 0; return ButtonEvent::Double; }
        return ButtonEvent::None;
    }

    ButtonTiming t_;
    bool immediate_;
    bool armed_;
    bool raw_ = false, stable_ = false, longFired_ = false;
    uint32_t rawSince_ = 0, pressedAt_ = 0, releasedAt_ = 0, lastRepeatAt_ = 0;
    uint8_t clicks_ = 0;
};

inline bool shouldIdleSleep(uint32_t now, uint32_t idleSince, uint32_t timeoutMs,
                            bool playing, bool transferActive, bool usbHost) {
    if (playing || transferActive || usbHost) return false;
    return uint32_t(now - idleSince) >= timeoutMs;
}

}
