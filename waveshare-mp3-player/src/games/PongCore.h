#pragma once
#include <algorithm>
#include <cstdlib>

namespace games::pong {

struct Point {
    int x, y;

    int distanceSquared(Point other) const {
        const int dx = x - other.x, dy = y - other.y;
        return dx * dx + dy * dy;
    }
};

struct Game {
    static constexpr int kWidth = 240, kHeight = 294, kStripHeight = 48;
    static constexpr int kLeft = 12, kRight = kWidth - 1 - kLeft, kTop = 68, kBottom = kHeight - 1 - kTop;
    static constexpr int kTopPaddle = kTop + 9, kPaddleHeight = 8;
    static constexpr int kBottomPaddle = kHeight - kTopPaddle - kPaddleHeight;
    static constexpr int kPaddleHalf = 26, kBallRadius = 4, kGoal = 7;
    static constexpr int kMinPaddle = kLeft + kPaddleHalf, kMaxPaddle = kRight - kPaddleHalf;
    static constexpr int kStepMs = 15, kScale = 1000, kStartSpeed = 90, kMaxSpeed = 230;
    static constexpr int kServeX = 23, kServeY = kStartSpeed;
    int paddle[2]{120, 120}, score[2]{};
    int x = 120 * kScale, y = kHeight / 2 * kScale;
    int dx = kServeX, dy = kServeY, speed = kStartSpeed, wait = 20, winner = 0;

    int ballX() const { return (x + kScale / 2) / kScale; }
    int ballY() const { return (y + kScale / 2) / kScale; }

    void movePaddle(int player, int target) {
        paddle[player] = std::clamp(target, kMinPaddle, kMaxPaddle);
    }

    static int face(int side) {
        return side ? kTopPaddle + kPaddleHeight + kBallRadius
                    : kBottomPaddle - kBallRadius - 1;
    }

    void step() {
        if (winner) return;
        if (wait) {
            --wait;
            return;
        }

        const int advanceX = dx * kStepMs, advanceY = dy * kStepMs;
        const int nextY = y + advanceY;
        const int end = dy > 0 ? 0 : 1;
        const int contactY = face(end) * kScale;
        const int reach = kPaddleHalf + kBallRadius;
        if (end ? y >= contactY && nextY <= contactY : y <= contactY && nextY >= contactY) {
            const int contactX = reflect(x + advanceX * (contactY - y) / advanceY);
            const int offset = contactX - paddle[end] * kScale;
            if (std::abs(offset) <= reach * kScale) {
                speed = std::min(kMaxSpeed, (speed * 105 + 50) / 100);
                const int angle = offset * 100 / (3 * reach * kScale);
                const int square = angle * angle;
                const int divisor = 10000 + square;
                dx = speed * 200 * angle / divisor;
                dy = (end ? speed : -speed) * (10000 - square) / divisor;
                x = contactX;
                y = contactY;
                return;
            }
        }

        const int nextX = x + advanceX;
        x = reflect(nextX);
        if (x != nextX) dx = -dx;
        y = nextY;
        if (y >= (kTop + kBallRadius) * kScale && y <= (kBottom - kBallRadius) * kScale) return;
        const int scorer = 1 - end;
        if (++score[scorer] == kGoal) winner = scorer + 1;
        x = 120 * kScale;
        y = kHeight / 2 * kScale;
        dx = (score[0] + score[1]) % 2 ? -kServeX : kServeX;
        dy = end ? kServeY : -kServeY;
        speed = kStartSpeed;
        wait = 20;
    }

private:
    static int reflect(int x) {
        constexpr int left = (kLeft + kBallRadius) * kScale;
        constexpr int right = (kRight - kBallRadius) * kScale;
        return x < left ? 2 * left - x : x > right ? 2 * right - x : x;
    }
};

struct Touches {
    void update(Game &game, const Point *points, int count) {
        int first = 0;
        if (count == 2 && active) {
            int direct = last[0].distanceSquared(points[0]);
            int swapped = last[0].distanceSquared(points[1]);
            if (active == 2) {
                direct += last[1].distanceSquared(points[1]);
                swapped += last[1].distanceSquared(points[0]);
            }
            first = swapped < direct ? 1 : 0;
        }

        if (count == 1 && active == 2 && last[1].distanceSquared(points[0]) < last[0].distanceSquared(points[0]))
            owner[0] = owner[1];

        bool moved[2]{};
        for (int i = 0; i < count; ++i) {
            const auto point = points[i ^ first];
            last[i] = point;
            if (i >= active) {
                owner[i] = -1;
                if (point.x >= 0 && point.x < Game::kWidth) {
                    if (point.y >= 0 && point.y < Game::kStripHeight) owner[i] = 1;
                    if (point.y >= Game::kHeight - Game::kStripHeight && point.y < Game::kHeight) owner[i] = 0;
                }
            }
            const int side = owner[i];
            if (side >= 0 && !moved[side]) {
                game.movePaddle(side, point.x);
                moved[side] = true;
            }
        }
        active = count;
    }

private:
    Point last[2]{};
    int owner[2]{}, active = 0;
};

}
