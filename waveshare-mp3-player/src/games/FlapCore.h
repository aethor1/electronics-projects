#pragma once
#include <stdint.h>

namespace games {

struct FlapGate {
    int32_t x;
    int16_t gapY;
    int16_t gapH;
    bool passed;
};

struct FlapCore {
    static constexpr int kFieldW = 240;
    static constexpr int kSkyH = 240;
    static constexpr int kGroundH = 18;
    static constexpr int kFieldH = kSkyH + kGroundH;
    static constexpr int kScale = 16;
    static constexpr int kNoteX = 64;
    static constexpr int kHitRx = 6;
    static constexpr int kHitRy = 6;
    static constexpr int kCeilY = 22;
    static constexpr int kGateW = 30;
    static constexpr int kGateSpacing = 126;
    static constexpr int kMaxGates = 3;
    static constexpr int kGapStart = 88;
    static constexpr int kGapMin = 66;
    static constexpr int kGapMargin = 26;
    static constexpr int kGravity = 11;
    static constexpr int kFlapVel = -92;
    static constexpr int kMaxFall = 128;
    static constexpr int kSpeedStart = 34;
    static constexpr int kSpeedMax = 60;
    static constexpr uint32_t kStepMs = 33;
    static constexpr int kMaxCatchUpSteps = 2;

    static int stepsForElapsed(uint32_t elapsedMs) {
        if (elapsedMs < kStepMs) return 0;
        uint32_t n = elapsedMs / kStepMs;
        return n > uint32_t(kMaxCatchUpSteps) ? kMaxCatchUpSteps : int(n);
    }

    enum class State : uint8_t { Ready, Playing, Over };

    State state = State::Ready;
    int32_t noteY = (kSkyH / 2) * kScale;
    int32_t velY = 0;
    uint32_t score = 0;
    uint32_t rng = 0x12345678u;
    uint16_t ticks = 0;
    FlapGate gates[kMaxGates]{};

    uint32_t nextRand() {
        uint32_t x = rng ? rng : 0x9E3779B9u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng = x;
        return x;
    }

    int32_t currentSpeed() const {
        int32_t s = kSpeedStart + int32_t(score / 2);
        return s > kSpeedMax ? kSpeedMax : s;
    }

    int16_t currentGap() const {
        int32_t g = kGapStart - int32_t(score / 2);
        return int16_t(g < kGapMin ? kGapMin : g);
    }

    int16_t pickGapY(int16_t gapH) {
        int16_t minY = int16_t(kGapMargin + gapH / 2);
        int16_t maxY = int16_t(kSkyH - kGapMargin - gapH / 2);
        int16_t span = int16_t(maxY - minY + 1);
        if (span <= 1) return int16_t(kSkyH / 2);
        return int16_t(minY + int16_t(nextRand() % uint32_t(span)));
    }

    void reset(uint32_t seed) {
        rng = seed ? seed : 0xA5A51234u;
        state = State::Ready;
        noteY = (kSkyH / 2) * kScale;
        velY = 0;
        score = 0;
        ticks = 0;
        for (int i = 0; i < kMaxGates; ++i) {
            gates[i].x = (kFieldW + 44 + i * kGateSpacing) * kScale;
            gates[i].gapH = kGapStart;
            gates[i].gapY = pickGapY(gates[i].gapH);
            gates[i].passed = false;
        }
    }

    void flap() {
        if (state == State::Over) return;
        if (state == State::Ready) state = State::Playing;
        velY = kFlapVel;
    }

    int notePxY() const { return int(noteY / kScale); }

    bool checkGateHit(const FlapGate &g) const {
        int gx = int(g.x / kScale);
        int nx = kNoteX;
        int ny = notePxY();
        if (nx + kHitRx <= gx || nx - kHitRx >= gx + kGateW) return false;
        int topEdge = g.gapY - g.gapH / 2;
        int botEdge = g.gapY + g.gapH / 2;
        return (ny - kHitRy < topEdge) || (ny + kHitRy > botEdge);
    }

    void step() {
        ++ticks;
        if (state != State::Playing) return;
        velY += kGravity;
        if (velY > kMaxFall) velY = kMaxFall;
        noteY += velY;
        if (noteY < kCeilY * kScale) {
            noteY = kCeilY * kScale;
            if (velY < 0) velY = 0;
        }
        if (notePxY() + kHitRy >= kSkyH) {
            noteY = (kSkyH - kHitRy) * kScale;
            state = State::Over;
            return;
        }
        int32_t spd = currentSpeed();
        int32_t maxX = 0;
        for (int i = 0; i < kMaxGates; ++i) {
            gates[i].x -= spd;
            if (gates[i].x > maxX) maxX = gates[i].x;
        }
        for (int i = 0; i < kMaxGates; ++i) {
            int gx = int(gates[i].x / kScale);
            if (!gates[i].passed && gx + kGateW / 2 < kNoteX) {
                gates[i].passed = true;
                ++score;
            }
            if (checkGateHit(gates[i])) {
                state = State::Over;
                return;
            }
        }
        for (int i = 0; i < kMaxGates; ++i) {
            if (gates[i].x + kGateW * kScale < 0) {
                gates[i].x = maxX + kGateSpacing * kScale;
                maxX = gates[i].x;
                gates[i].gapH = currentGap();
                gates[i].gapY = pickGapY(gates[i].gapH);
                gates[i].passed = false;
            }
        }
    }
};

}
