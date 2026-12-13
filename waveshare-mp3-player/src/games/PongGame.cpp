#include "PongCore.h"
#include "GameScene.h"
#include <cstdio>

namespace games {
namespace {

Scene scene;
pong::Game game;
lv_timer_t *timer;
bool started;
using Court = pong::Game;
constexpr Box court{Court::kLeft, Court::kTop, Court::kRight - Court::kLeft + 1, Court::kBottom - Court::kTop + 1};

Box paddleAt(const Court &state, int side) {
    return {state.paddle[side] - Court::kPaddleHalf, side ? Court::kTopPaddle : Court::kBottomPaddle,
            2 * Court::kPaddleHalf + 1, Court::kPaddleHeight};
}

Box ballAt(const Court &state) {
    return {state.x - Court::kBallRadius, state.y - Court::kBallRadius, 2 * Court::kBallRadius + 1,
            2 * Court::kBallRadius + 1};
}

void draw(const Paint &p) {
    const auto &c = scene.palette;
    if (!started) {
        scene.modal(p, "Paddle Duel", "Paddle Duel", host.touchPoints ? "Drag your paddle. First to 7." : "Two-touch input unavailable");
        return;
    }
    if (game.winner) {
        char score[2][28];
        for (int i : {0, 1})
            snprintf(score[i], sizeof(score[i]), "You %d  |  %d Rival", game.score[i], game.score[1 - i]);
        scene.modal(p, game.winner == 1 ? "You win" : "Player 2 wins",
                    game.winner == 2 ? "You win" : "Player 1 wins", score[0], false, score[1]);
        return;
    }
    p.rect({0, 0, kWidth, kHeight}, c.body);
    p.rect(court, c.panel, 9, c.line, 1);
    for (int x = 20; x < 220; x += 16) p.rect({x, 146, 8, 2}, c.line);
    p.rect(paddleAt(game, 0), c.hi, 4, c.body, 1);
    p.rect(paddleAt(game, 1), c.danger, 4, c.body, 1);
    p.rect(ballAt(game), c.ink, LV_RADIUS_CIRCLE, c.body, 1);
    for (bool top : {false, true}) {
        char score[28];
        snprintf(score, sizeof(score), "You %d  |  %d Rival", game.score[top], game.score[!top]);
        scene.bar(p, score, top, true);
    }
}

void tick(lv_timer_t *) {
    const auto before = game;
    if (host.touchPoints) {
        const auto origin = scene.origin();
        lv_point_t points[2];
        const size_t count = std::min<size_t>(2, host.touchPoints(points, 2));
        int nearest[2]{kWidth, kWidth};
        int targets[2]{game.paddle[0], game.paddle[1]};
        for (size_t i = 0; i < count; ++i) {
            const int x = points[i].x - origin.x, y = points[i].y - origin.y;
            if (!Box{0, 32, kWidth, kHeight - 64}.hit(x, y)) continue;
            const int side = y < kHeight / 2 ? 1 : 0;
            const int distance = std::abs(x - game.paddle[side]);
            if (distance < nearest[side]) {
                nearest[side] = distance;
                targets[side] = x;
            }
        }
        for (int side = 0; side < 2; ++side) game.movePaddle(side, targets[side]);
    }
    game.step();
    if (game.winner) {
        lv_timer_pause(timer);
        scene.dirty();
        return;
    }
    if (game.score[0] != before.score[0] || game.score[1] != before.score[1]) scene.statusDirty();
    for (int side = 0; side < 2; ++side)
        if (before.paddle[side] != game.paddle[side]) {
            scene.dirty(paddleAt(before, side));
            scene.dirty(paddleAt(game, side));
        }
    if (before.x != game.x || before.y != game.y) {
        scene.dirty(ballAt(before));
        scene.dirty(ballAt(game));
    }
}

void tap(int x, int y) {
    if (!host.touchPoints || (started && !game.winner) || !Scene::either(Scene::newButton, x, y)) return;
    if (!timer) timer = lv_timer_create(tick, 15, nullptr);
    if (!timer) return;
    game = {};
    started = true;
    lv_timer_reset(timer);
    lv_timer_resume(timer);
    scene.dirty();
}

void open(lv_obj_t *parent) {
    started = false;
    scene.open(parent, draw, tap);
}

void close() {
    if (timer) lv_timer_del(timer);
    timer = nullptr;
    scene.close();
}

}

extern const App kPongApp{"pong", "Paddle Duel", "2 players", open, close};

}

