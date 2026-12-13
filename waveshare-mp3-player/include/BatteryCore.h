#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace player {

struct BatteryConfig {
    float capacityMah = 3000;
    float usableFraction = 0.95f;
    float dischargeMa = 120;
    float chargeMa = 1500;
    uint16_t sagMv = 15;
    uint16_t chargeRiseMv = 90;
    uint16_t constantVoltageMv = 4175;
    uint16_t cutoffMv = 3300;
    uint16_t absentMv = 1000;
    uint32_t cutoffMs = 15000;
    uint32_t settleMs = 10000;
    uint16_t stepMv = 60;
    uint32_t stepWindowMs = 20000;
    float taperFromPercent = 85;
    float taperMinutes = 60;
};

inline float lipoPercent(float mv) {
    struct Point { uint16_t mv; uint8_t percent; };
    static const Point curve[] = {{3270, 0}, {3610, 5}, {3690, 10}, {3710, 15}, {3730, 20}, {3750, 25}, {3770, 30},
                                  {3790, 35}, {3800, 40}, {3820, 45}, {3840, 50}, {3850, 55}, {3870, 60}, {3910, 65},
                                  {3950, 70}, {3980, 75}, {4020, 80}, {4060, 85}, {4095, 90}, {4130, 95}, {4160, 100}};
    const size_t count = sizeof(curve) / sizeof(curve[0]);
    if (mv <= curve[0].mv) return 0;
    for (size_t i = 1; i < count; ++i)
        if (mv < curve[i].mv)
            return curve[i - 1].percent + (mv - curve[i - 1].mv) * (curve[i].percent - curve[i - 1].percent) / float(curve[i].mv - curve[i - 1].mv);
    return 100;
}

class BatteryModel {
public:
    explicit BatteryModel(const BatteryConfig &config = BatteryConfig()) : c_(config), dischargeMa_(config.dischargeMa), chargeMa_(config.chargeMa) {}

    void setLearned(float dischargeMa, float chargeMa) {
        if (dischargeMa >= kMinDischarge && dischargeMa <= kMaxDischarge) dischargeMa_ = dischargeMa;
        if (chargeMa >= kMinCharge && chargeMa <= kMaxCharge) chargeMa_ = chargeMa;
    }

    void update(uint32_t now, float mv, bool usbHost) {
        if (!started_) {
            started_ = true;
            mv_ = reference_ = extreme_ = mv;
            referenceAt_ = last_ = now;
            host_ = usbHost;
            powered_ = usbHost || mv >= c_.constantVoltageMv;
            rise_ = c_.chargeRiseMv;
            percent_ = lipoPercent(powered_ ? mv - rise_ : mv + c_.sagMv);
            enter(now, mv, false);
            return;
        }
        const uint32_t elapsed = now - last_;
        last_ = now;
        const float previous = mv_;
        mv_ += (mv - mv_) * 0.3f;

        bool powered = powered_;
        if (usbHost) powered = true;
        else if (host_) powered = false;
        else if (powered_) {
            if (mv_ > extreme_) extreme_ = mv_;
            if (mv_ < extreme_ - c_.stepMv) powered = false;
        } else {
            if (now - referenceAt_ >= c_.stepWindowMs || mv_ < reference_) { reference_ = mv_; referenceAt_ = now; }
            if (mv_ > reference_ + c_.stepMv || mv_ >= c_.constantVoltageMv + 10) powered = true;
        }
        host_ = usbHost;
        if (powered != powered_) {
            before_ = powered ? (usbHost ? previous : reference_) : previous;
            powered_ = powered;
            enter(now, mv, true);
        }

        if (!settled_ && now - changedAt_ >= c_.settleMs) {
            settled_ = true;
            if (powered_ && transitioned_) {
                rise_ = mv_ - before_;
                if (rise_ < 20) rise_ = 20;
                if (rise_ > 250) rise_ = 250;
            } else if (!powered_) percent_ = lipoPercent(mv_ + c_.sagMv);
            anchorPercent_ = percent_;
            anchorAt_ = now;
        }
        if (settled_) {
            if (powered_) charge(now, elapsed);
            else discharge(now, elapsed);
        }

        if (powered_ || mv_ >= c_.cutoffMv || mv_ < c_.absentMv) lowSince_ = now;
        empty_ = !powered_ && now - lowSince_ >= c_.cutoffMs;
    }

    float percent() const { return percent_; }
    int shownPercent() const { const int p = int(percent_ + 0.5f); return p < 0 ? 0 : p > 100 ? 100 : p; }
    float millivolts() const { return mv_; }
    bool powered() const { return powered_; }
    bool full() const { return powered_ && percent_ >= 99.5f; }
    bool low() const { return !powered_ && percent_ <= 15; }
    bool empty() const { return empty_; }
    float dischargeMa() const { return dischargeMa_; }
    float chargeMa() const { return chargeMa_; }
    bool takeLearned() { const bool changed = learned_; learned_ = false; return changed; }

    unsigned minutesLeft() const {
        return unsigned(percent_ / 100 * c_.capacityMah * c_.usableFraction / dischargeMa_ * 60);
    }
    unsigned minutesToFull() const {
        if (full()) return 0;
        const float bulk = percent_ < c_.taperFromPercent ? (c_.taperFromPercent - percent_) / 100 * c_.capacityMah / chargeMa_ * 60 : 0;
        const float from = percent_ > c_.taperFromPercent ? percent_ : c_.taperFromPercent;
        return unsigned(bulk + (100 - from) / (100 - c_.taperFromPercent) * c_.taperMinutes + 0.5f);
    }

private:
    static constexpr float kMinDischarge = 30, kMaxDischarge = 500, kMinCharge = 150, kMaxCharge = 2200;

    void enter(uint32_t now, float mv, bool transitioned) {
        changedAt_ = now;
        settled_ = false;
        transitioned_ = transitioned;
        extreme_ = mv_;
        reference_ = mv < mv_ ? mv : mv_;
        referenceAt_ = now;
        lowSince_ = now;
    }
    void move(float target, uint32_t elapsed, float perMinute) {
        const float step = perMinute * float(elapsed) / 60000;
        if (target > percent_ + step) target = percent_ + step;
        if (target < percent_ - step) target = percent_ - step;
        percent_ = target;
    }
    void charge(uint32_t now, uint32_t elapsed) {
        if (mv_ >= c_.constantVoltageMv) {
            const float rate = (100 - c_.taperFromPercent) / c_.taperMinutes;
            const float target = percent_ < c_.taperFromPercent ? c_.taperFromPercent : 100;
            move(target, elapsed, percent_ < c_.taperFromPercent ? 4 : rate);
            anchorPercent_ = percent_;
            anchorAt_ = now;
            return;
        }
        float target = lipoPercent(mv_ - rise_);
        if (target > 95) target = 95;
        if (target > percent_) move(target, elapsed, 2);
        learn(now, percent_ - anchorPercent_, chargeMa_, kMinCharge, kMaxCharge);
    }
    void discharge(uint32_t now, uint32_t elapsed) {
        const float target = lipoPercent(mv_ + c_.sagMv);
        if (target < percent_) move(target, elapsed, 2);
        learn(now, anchorPercent_ - percent_, dischargeMa_, kMinDischarge, kMaxDischarge);
    }
    void learn(uint32_t now, float change, float &average, float low, float high) {
        if (change < 5 || now == anchorAt_) return;
        float ma = change / 100 * c_.capacityMah * 3600000.0f / float(now - anchorAt_);
        if (ma < low) ma = low;
        if (ma > high) ma = high;
        average += (ma - average) * 0.4f;
        learned_ = true;
        anchorPercent_ = percent_;
        anchorAt_ = now;
    }

    BatteryConfig c_;
    float dischargeMa_, chargeMa_;
    float mv_ = 0, percent_ = 0, reference_ = 0, extreme_ = 0, before_ = 0, rise_ = 0, anchorPercent_ = 0;
    uint32_t last_ = 0, changedAt_ = 0, referenceAt_ = 0, anchorAt_ = 0, lowSince_ = 0;
    bool started_ = false, host_ = false, powered_ = false, settled_ = false, transitioned_ = false, empty_ = false, learned_ = false;
};

inline void batteryTimeText(char *out, size_t size, unsigned minutes) {
    const unsigned rounded = (minutes + 2) / 5 * 5;
    if (minutes < 10) snprintf(out, size, "%u min", minutes);
    else if (rounded < 60) snprintf(out, size, "%u min", rounded);
    else if (rounded >= 600 || rounded % 60 == 0) snprintf(out, size, "%u h", (rounded + 30) / 60);
    else snprintf(out, size, "%u h %u min", rounded / 60, rounded % 60);
}

}
