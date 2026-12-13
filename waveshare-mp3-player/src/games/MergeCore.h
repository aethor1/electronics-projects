#pragma once
#include <stdint.h>

namespace games {

struct MergeCore {
    static constexpr int kSize = 4;
    static constexpr int kCells = kSize * kSize;

    enum class Dir : uint8_t { Up = 0, Right = 1, Down = 2, Left = 3 };
    enum class State : uint8_t { Ready, Playing, Won, Over };

    State state = State::Ready;
    uint16_t cells[kCells]{};
    uint32_t score = 0;
    uint32_t rng = 0x31415926u;
    uint16_t lastDirtyMask = 0;
    bool reached2048 = false;

    uint32_t nextRand() {
        uint32_t x = rng ? rng : 0x9E3779B9u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng = x;
        return x;
    }

    int spawnTile() {
        int empty[kCells];
        int count = 0;
        for (int i = 0; i < kCells; ++i) {
            if (cells[i] == 0) empty[count++] = i;
        }
        if (count == 0) return -1;
        int idx = empty[nextRand() % uint32_t(count)];
        cells[idx] = (nextRand() % 10u == 0u) ? 4 : 2;
        return idx;
    }

    void reset(uint32_t seed) {
        rng = seed ? seed : 0x20482048u;
        state = State::Ready;
        score = 0;
        reached2048 = false;
        lastDirtyMask = 0xFFFFu;
        for (int i = 0; i < kCells; ++i) cells[i] = 0;
        spawnTile();
        spawnTile();
    }

    void start() {
        if (state == State::Ready) state = State::Playing;
    }

    void keepPlaying() {
        if (state == State::Won) {
            state = canMove() ? State::Playing : State::Over;
        }
    }

    bool canMove() const {
        for (int r = 0; r < kSize; ++r) {
            for (int c = 0; c < kSize; ++c) {
                uint16_t v = cells[r * kSize + c];
                if (v == 0) return true;
                if (c + 1 < kSize && cells[r * kSize + c + 1] == v) return true;
                if (r + 1 < kSize && cells[(r + 1) * kSize + c] == v) return true;
            }
        }
        return false;
    }

    uint16_t maxTile() const {
        uint16_t m = 0;
        for (int i = 0; i < kCells; ++i) {
            if (cells[i] > m) m = cells[i];
        }
        return m;
    }

    bool swipe(Dir d) {
        lastDirtyMask = 0;
        if (state == State::Over || state == State::Won) return false;
        if (state == State::Ready) state = State::Playing;

        uint16_t before[kCells];
        for (int i = 0; i < kCells; ++i) before[i] = cells[i];

        bool moved = false;
        for (int line = 0; line < kSize; ++line) {
            uint16_t vals[kSize];
            int idx[kSize];
            for (int k = 0; k < kSize; ++k) {
                int r = 0, c = 0;
                if (d == Dir::Left) { r = line; c = k; }
                else if (d == Dir::Right) { r = line; c = kSize - 1 - k; }
                else if (d == Dir::Up) { r = k; c = line; }
                else { r = kSize - 1 - k; c = line; }
                idx[k] = r * kSize + c;
                vals[k] = cells[idx[k]];
            }

            uint16_t packed[kSize]{};
            int p = 0;
            for (int k = 0; k < kSize; ++k) {
                if (vals[k] != 0) packed[p++] = vals[k];
            }

            uint16_t out[kSize]{};
            int o = 0;
            for (int k = 0; k < p; ++k) {
                if (k + 1 < p && packed[k] == packed[k + 1]) {
                    uint16_t merged = uint16_t(packed[k] * 2);
                    out[o++] = merged;
                    score += merged;
                    ++k;
                } else {
                    out[o++] = packed[k];
                }
            }

            for (int k = 0; k < kSize; ++k) {
                if (cells[idx[k]] != out[k]) {
                    cells[idx[k]] = out[k];
                    moved = true;
                }
            }
        }

        if (!moved) return false;

        spawnTile();
        for (int i = 0; i < kCells; ++i) {
            if (cells[i] != before[i]) lastDirtyMask |= uint16_t(1u << i);
        }

        if (!reached2048 && maxTile() >= 2048) {
            reached2048 = true;
            state = State::Won;
        } else if (!canMove()) {
            state = State::Over;
        }
        return true;
    }
};

}
