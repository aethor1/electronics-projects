#pragma once
#include <algorithm>
#include <cstdlib>

namespace games::pong {

struct Game {
    static constexpr int kLeft = 12, kRight = 227, kTop = 38, kBottom = 255;
    static constexpr int kTopPaddle = 56, kBottomPaddle = 237;
    static constexpr int kPaddleHalf = 26, kPaddleHeight = 8, kBallRadius = 4, kGoal = 7;
    int paddle[2]{120, 120}, score[2]{};
    int x = 120, y = 147, dx = 2, dy = 3, wait = 20, winner = 0;

    void movePaddle(int player, int target) {
        paddle[player] = std::clamp(target, kLeft + kPaddleHalf, kRight - kPaddleHalf);
    }

    void step() {
        if (winner) return;
        if (wait) {
            --wait;
            return;
        }
        x += dx;
        const int left = kLeft + kBallRadius, right = kRight - kBallRadius;
        if (x < left || x > right) {
            x = x < left ? 2 * left - x : 2 * right - x;
            dx = -dx;
        }

        const int next = y + dy;
        const int end = dy > 0 ? 0 : 1;
        const int face = end == 0 ? kBottomPaddle - kBallRadius - 1 : kTopPaddle + kPaddleHeight + kBallRadius;
        if ((end == 0 ? y <= face && next >= face : y >= face && next <= face) &&
            std::abs(x - paddle[end]) <= kPaddleHalf + kBallRadius) {
            const int offset = x - paddle[end];
            dx = offset > 0 ? 1 + offset / 8 : offset < 0 ? -1 + offset / 8 : (dx < 0 ? -1 : 1);
            y = face;
            dy = (end == 0 ? -1 : 1) * std::min(5, std::abs(dy) + 1);
            return;
        }
        y = next;
        if (y >= kTop + kBallRadius && y <= kBottom - kBallRadius) return;
        const int scorer = 1 - end;
        if (++score[scorer] == kGoal) winner = scorer + 1;
        x = 120;
        y = 147;
        dx = (score[0] + score[1]) % 2 ? -2 : 2;
        dy = end == 0 ? -3 : 3;
        wait = 20;
    }
};

}

