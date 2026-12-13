#pragma once
#include <stdint.h>

namespace games {

struct SnakeStepResult {
    bool moved = false;
    bool ate = false;
    int16_t oldHead = -1;
    int16_t newHead = -1;
    int16_t removedTail = -1;
    int16_t oldFood = -1;
    int16_t newFood = -1;
};

struct SnakeCore {
    static constexpr int kCols = 15;
    static constexpr int kRows = 16;
    static constexpr int kMaxCells = kCols * kRows;
    static constexpr uint32_t kStartMs = 170;
    static constexpr uint32_t kMinMs = 85;

    enum class Dir : uint8_t { Up = 0, Right = 1, Down = 2, Left = 3 };
    enum class State : uint8_t { Ready, Playing, Over, Won };

    State state = State::Ready;
    Dir dir = Dir::Right;
    Dir pending[2]{Dir::Right, Dir::Right};
    uint8_t pendingCount = 0;
    uint8_t body[kMaxCells]{};
    uint16_t length = 0;
    int16_t food = -1;
    uint32_t score = 0;
    uint32_t rng = 0x2468ACE1u;

    static int16_t cellOf(int x, int y) { return int16_t(y * kCols + x); }
    static int colOf(int16_t c) { return c % kCols; }
    static int rowOf(int16_t c) { return c / kCols; }

    static bool isOpposite(Dir a, Dir b) {
        return ((uint8_t(a) ^ uint8_t(b)) == 2u);
    }

    uint32_t nextRand() {
        uint32_t x = rng ? rng : 0x9E3779B9u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng = x;
        return x;
    }

    uint32_t stepMs() const {
        uint32_t dec = score * 4u;
        return dec >= (kStartMs - kMinMs) ? kMinMs : (kStartMs - dec);
    }

    bool occupies(int16_t cell, uint16_t checkLen) const {
        for (uint16_t i = 0; i < checkLen; ++i) {
            if (int16_t(body[i]) == cell) return true;
        }
        return false;
    }

    bool spawnFood() {
        int empty = kMaxCells - int(length);
        if (empty <= 0) {
            food = -1;
            return false;
        }
        int pick = int(nextRand() % uint32_t(empty));
        for (int16_t c = 0; c < kMaxCells; ++c) {
            if (!occupies(c, length)) {
                if (pick == 0) {
                    food = c;
                    return true;
                }
                --pick;
            }
        }
        return false;
    }

    void reset(uint32_t seed) {
        rng = seed ? seed : 0xCAFEBABEu;
        state = State::Ready;
        dir = Dir::Right;
        pendingCount = 0;
        score = 0;
        length = 3;
        int cy = kRows / 2;
        int cx = kCols / 2;
        body[0] = uint8_t(cellOf(cx, cy));
        body[1] = uint8_t(cellOf(cx - 1, cy));
        body[2] = uint8_t(cellOf(cx - 2, cy));
        spawnFood();
    }

    void start() {
        if (state == State::Ready) state = State::Playing;
    }

    bool queueDir(Dir next) {
        if (state == State::Over || state == State::Won) return false;
        if (state == State::Ready) {
            if (isOpposite(dir, next)) return false;
            state = State::Playing;
        }
        Dir ref = pendingCount > 0 ? pending[pendingCount - 1] : dir;
        if (ref == next || isOpposite(ref, next)) return false;
        if (pendingCount < 2) {
            pending[pendingCount++] = next;
            return true;
        }
        pending[1] = next;
        return true;
    }

    SnakeStepResult step() {
        SnakeStepResult res{};
        if (state != State::Playing) return res;
        if (pendingCount > 0) {
            dir = pending[0];
            if (pendingCount == 2) pending[0] = pending[1];
            --pendingCount;
        }
        int16_t head = int16_t(body[0]);
        int nx = colOf(head);
        int ny = rowOf(head);
        if (dir == Dir::Up) --ny;
        else if (dir == Dir::Down) ++ny;
        else if (dir == Dir::Left) --nx;
        else ++nx;

        if (nx < 0 || nx >= kCols || ny < 0 || ny >= kRows) {
            state = State::Over;
            return res;
        }
        int16_t nextCell = cellOf(nx, ny);
        bool eating = (nextCell == food);
        uint16_t checkLen = eating ? length : uint16_t(length - 1);
        if (occupies(nextCell, checkLen)) {
            state = State::Over;
            return res;
        }

        res.moved = true;
        res.ate = eating;
        res.oldHead = head;
        res.newHead = nextCell;

        if (eating) {
            for (int i = int(length); i > 0; --i) body[i] = body[i - 1];
            body[0] = uint8_t(nextCell);
            ++length;
            ++score;
            res.oldFood = food;
            if (!spawnFood()) {
                state = State::Won;
            }
            res.newFood = food;
        } else {
            res.removedTail = int16_t(body[length - 1]);
            for (int i = int(length) - 1; i > 0; --i) body[i] = body[i - 1];
            body[0] = uint8_t(nextCell);
        }
        return res;
    }
};

}
