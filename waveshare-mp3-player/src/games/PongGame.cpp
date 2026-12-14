#include "PongCore.h"
#include "GameScene.h"
#include <cstdio>

namespace games {
namespace {

Scene scene;
using Court = pong::Game;
Court game;
pong::Touches fingers;
lv_timer_t *timer;
uint32_t lastStep;
bool started;
static_assert(kWidth == Court::kWidth && kHeight == Court::kHeight);
constexpr Box court{Court::kLeft, Court::kTop, Court::kRight - Court::kLeft + 1, Court::kBottom - Court::kTop + 1};
constexpr Box strip{0, kHeight - Court::kStripHeight, kWidth, Court::kStripHeight};
constexpr int sliderY = strip.y + strip.h / 2;
constexpr Box track{Court::kMinPaddle - 4, sliderY - 3, Court::kMaxPaddle - Court::kMinPaddle + 9, 7};
constexpr Box scoreBox{(kWidth - 120) / 2, Court::kBottom + 1, 120, strip.y - Court::kBottom - 1};
constexpr const char *name = "Ping Pong";

Box paddleAt(const Court &state, int side) {
    return {state.paddle[side] - Court::kPaddleHalf, side ? Court::kTopPaddle : Court::kBottomPaddle,
            2 * Court::kPaddleHalf + 1, Court::kPaddleHeight};
}

Box thumbAt(const Court &state, int side) {
    return {state.paddle[side] - 15, side ? kHeight - 1 - sliderY - 15 : sliderY - 15, 31, 31};
}

Box ballAt(const Court &state) {
    return {state.ballX() - Court::kBallRadius, state.ballY() - Court::kBallRadius,
            2 * Court::kBallRadius + 1, 2 * Court::kBallRadius + 1};
}

void draw(const Paint &p) {
    const auto &c = scene.palette;
    if (!started) {
        scene.modal(p, name, name, host.touchPoints ? "Slide at your end. First to 7." : "Two-touch input unavailable");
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
    for (int side : {0, 1}) {
        const auto color = side ? c.danger : c.hi;
        const auto thumb = thumbAt(game, side);
        p.rect(paddleAt(game, side), color, 4);
        p.rect(strip.facing(side), c.panel);
        p.rect(track.facing(side), c.muted, 3);
        p.rect(thumb, color, LV_RADIUS_CIRCLE, c.body, 2);
        for (int dx : {8, 14, 20}) p.rect({thumb.x + dx, thumb.y + 10, 3, 11}, c.panel, 1);
        char score[28];
        snprintf(score, sizeof(score), "You %d  |  %d Rival", game.score[side], game.score[1 - side]);
        p.text(scoreBox.facing(side), score, color, side, &lv_font_montserrat_12);
    }
    p.rect(ballAt(game), c.ink, LV_RADIUS_CIRCLE, c.body, 1);
}

void tick(lv_timer_t *) {
    const auto before = game;
    const auto origin = scene.origin();
    lv_point_t points[2];
    const int count = int(std::min<size_t>(2, host.touchPoints(points, 2)));
    pong::Point local[2];
    for (int i = 0; i < count; ++i) local[i] = {points[i].x - origin.x, points[i].y - origin.y};
    fingers.update(game, local, count);

    const uint32_t now = lv_tick_get();
    const uint32_t elapsed = std::min(now - lastStep, uint32_t(120));
    lastStep = now - elapsed % Court::kStepMs;
    for (uint32_t i = 0; i < elapsed / Court::kStepMs; ++i) game.step();
    if (game.winner) {
        lv_timer_pause(timer);
        scene.dirty();
        return;
    }
    if (game.score[0] != before.score[0] || game.score[1] != before.score[1]) {
        scene.dirty(scoreBox);
        scene.dirty(scoreBox.facing(true));
    }
    for (int side : {0, 1})
        if (before.paddle[side] != game.paddle[side]) {
            scene.dirty(paddleAt(before, side));
            scene.dirty(paddleAt(game, side));
            scene.dirty(thumbAt(before, side));
            scene.dirty(thumbAt(game, side));
        }
    if (before.ballX() != game.ballX() || before.ballY() != game.ballY()) {
        scene.dirty(ballAt(before));
        scene.dirty(ballAt(game));
    }
}

void tap(int x, int y) {
    if (!host.touchPoints || (started && !game.winner) || !Scene::either(Scene::newButton, x, y)) return;
    if (!timer) timer = lv_timer_create(tick, Court::kStepMs, nullptr);
    if (!timer) return;
    game = {};
    fingers = {};
    started = true;
    lastStep = lv_tick_get();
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

extern const App kPongApp{"pong", name, "2 players", open, close};

}
