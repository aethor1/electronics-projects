#include "SnakeCore.h"
#include "GameApi.h"
#include "Swipe.h"
#include "Theme.h"
#include <stdio.h>
#include <string.h>

namespace {

using games::SnakeCore;
using games::SnakeStepResult;

constexpr char kId[] = "snake";
constexpr int kHudH = 36;
constexpr int kCell = 15;
constexpr int kBoardW = SnakeCore::kCols * kCell;
constexpr int kBoardH = SnakeCore::kRows * kCell;
constexpr int kBoardX = (games::kWidth - kBoardW) / 2;
constexpr int kBoardY = 9;

ui::Theme th;
SnakeCore core;
games::Swipe swipe{true};
uint32_t bestScore = 0;
bool newBest = false;
bool pressedNewBtn = false;
bool suppressNewClick = false;
lv_point_t newPressPt{};

lv_obj_t *scoreLabel = nullptr;
lv_obj_t *bestLabel = nullptr;
lv_obj_t *newBtn = nullptr;
lv_obj_t *arena = nullptr;
lv_obj_t *startCard = nullptr;
lv_obj_t *overCard = nullptr;
lv_obj_t *overTitle = nullptr;
lv_obj_t *overScore = nullptr;
lv_obj_t *overBest = nullptr;
lv_timer_t *loopTimer = nullptr;

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }

uint32_t seedRng() {
    if (games::host.random) return games::host.random();
    static uint32_t s = 0x736E616Bu;
    s = s * 1664525u + 1013904223u;
    return s;
}

void setText(lv_obj_t *lbl, const char *txt) {
    if (lbl && strcmp(lv_label_get_text(lbl), txt)) lv_label_set_text(lbl, txt);
}

void setHidden(lv_obj_t *obj, bool hide) {
    if (!obj) return;
    if (hide) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void syncHud() {
    char buf[24];
    snprintf(buf, sizeof(buf), "Score %u", unsigned(core.score));
    setText(scoreLabel, buf);
    snprintf(buf, sizeof(buf), "Best %u", unsigned(bestScore));
    setText(bestLabel, buf);
}

void syncOverlays() {
    setHidden(startCard, core.state != SnakeCore::State::Ready);
    bool ended = core.state == SnakeCore::State::Over || core.state == SnakeCore::State::Won;
    setHidden(overCard, !ended);
    if (ended) {
        bool won = core.state == SnakeCore::State::Won;
        setText(overTitle, won ? "YOU WIN!" : "GAME OVER");
        lv_obj_set_style_text_color(overTitle, hex(won ? th.hi : th.danger), 0);
        lv_obj_set_style_border_color(overCard, hex(won ? th.hi : th.danger), 0);
        char buf[32];
        snprintf(buf, sizeof(buf), "Score: %u", unsigned(core.score));
        setText(overScore, buf);
        snprintf(buf, sizeof(buf), newBest ? "New Best: %u" : "Best: %u", unsigned(bestScore));
        setText(overBest, buf);
        lv_obj_set_style_text_color(overBest, hex(newBest ? th.hi : th.muted), 0);
    }
}

void invalidateCell(int16_t cell) {
    if (!arena || cell < 0 || cell >= SnakeCore::kMaxCells) return;
    lv_area_t base;
    lv_obj_get_coords(arena, &base);
    int c = SnakeCore::colOf(cell);
    int r = SnakeCore::rowOf(cell);
    lv_area_t a;
    a.x1 = lv_coord_t(base.x1 + kBoardX + c * kCell);
    a.y1 = lv_coord_t(base.y1 + kBoardY + r * kCell);
    a.x2 = lv_coord_t(a.x1 + kCell - 1);
    a.y2 = lv_coord_t(a.y1 + kCell - 1);
    lv_obj_invalidate_area(arena, &a);
}

void startNewGame() {
    core.reset(seedRng());
    newBest = false;
    swipe.cancel();
    pressedNewBtn = false;
    suppressNewClick = false;
    if (loopTimer) lv_timer_set_period(loopTimer, core.stepMs());
    syncHud();
    syncOverlays();
    if (arena) lv_obj_invalidate(arena);
}

void onDraw(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t base;
    lv_obj_get_coords(arena, &base);
    int ox = base.x1 + kBoardX;
    int oy = base.y1 + kBoardY;

    lv_draw_rect_dsc_t frame;
    lv_draw_rect_dsc_init(&frame);
    frame.bg_color = hex(th.body);
    frame.bg_opa = LV_OPA_COVER;
    frame.border_color = hex(th.line);
    frame.border_width = 2;
    frame.radius = 4;
    lv_area_t fa{lv_coord_t(ox - 2), lv_coord_t(oy - 2),
                 lv_coord_t(ox + kBoardW + 1), lv_coord_t(oy + kBoardH + 1)};
    lv_draw_rect(ctx, &frame, &fa);

    lv_draw_rect_dsc_t sq;
    lv_draw_rect_dsc_init(&sq);
    sq.bg_opa = LV_OPA_COVER;
    for (int r = 0; r < SnakeCore::kRows; ++r) {
        for (int c = 0; c < SnakeCore::kCols; ++c) {
            sq.bg_color = hex(((r + c) & 1) ? th.panel : th.body);
            lv_area_t ca{lv_coord_t(ox + c * kCell), lv_coord_t(oy + r * kCell),
                         lv_coord_t(ox + (c + 1) * kCell - 1), lv_coord_t(oy + (r + 1) * kCell - 1)};
            lv_draw_rect(ctx, &sq, &ca);
        }
    }

    if (core.food >= 0) {
        int fc = SnakeCore::colOf(core.food);
        int fr = SnakeCore::rowOf(core.food);
        lv_draw_rect_dsc_t fd;
        lv_draw_rect_dsc_init(&fd);
        fd.bg_color = hex(th.danger);
        fd.bg_opa = LV_OPA_COVER;
        fd.border_color = hex(th.ink);
        fd.border_width = 1;
        fd.radius = LV_RADIUS_CIRCLE;
        lv_area_t fda{lv_coord_t(ox + fc * kCell + 2), lv_coord_t(oy + fr * kCell + 2),
                      lv_coord_t(ox + (fc + 1) * kCell - 3), lv_coord_t(oy + (fr + 1) * kCell - 3)};
        lv_draw_rect(ctx, &fd, &fda);
    }

    lv_draw_rect_dsc_t seg;
    lv_draw_rect_dsc_init(&seg);
    seg.bg_opa = LV_OPA_COVER;
    seg.border_color = hex(th.ink);
    seg.border_width = 1;
    for (int i = int(core.length) - 1; i >= 0; --i) {
        int16_t cell = int16_t(core.body[i]);
        int c = SnakeCore::colOf(cell);
        int r = SnakeCore::rowOf(cell);
        bool isHead = (i == 0);
        seg.bg_color = hex(isHead ? th.hi : th.accent);
        seg.radius = isHead ? 4 : 3;
        lv_area_t sa{lv_coord_t(ox + c * kCell + 1), lv_coord_t(oy + r * kCell + 1),
                     lv_coord_t(ox + (c + 1) * kCell - 2), lv_coord_t(oy + (r + 1) * kCell - 2)};
        lv_draw_rect(ctx, &seg, &sa);

        if (isHead) {
            lv_draw_rect_dsc_t eye;
            lv_draw_rect_dsc_init(&eye);
            eye.bg_color = hex(th.body);
            eye.bg_opa = LV_OPA_COVER;
            eye.radius = 1;
            int ex1 = 4, ey1 = 4, ex2 = 9, ey2 = 4;
            if (core.dir == SnakeCore::Dir::Right) { ex1 = 9; ey1 = 4; ex2 = 9; ey2 = 9; }
            else if (core.dir == SnakeCore::Dir::Left) { ex1 = 4; ey1 = 4; ex2 = 4; ey2 = 9; }
            else if (core.dir == SnakeCore::Dir::Down) { ex1 = 4; ey1 = 9; ex2 = 9; ey2 = 9; }
            lv_area_t e1{lv_coord_t(ox + c * kCell + ex1), lv_coord_t(oy + r * kCell + ey1),
                         lv_coord_t(ox + c * kCell + ex1 + 1), lv_coord_t(oy + r * kCell + ey1 + 1)};
            lv_area_t e2{lv_coord_t(ox + c * kCell + ex2), lv_coord_t(oy + r * kCell + ey2),
                         lv_coord_t(ox + c * kCell + ex2 + 1), lv_coord_t(oy + r * kCell + ey2 + 1)};
            lv_draw_rect(ctx, &eye, &e1);
            lv_draw_rect(ctx, &eye, &e2);
        }
    }
}

void onTick(lv_timer_t *) {
    if (core.state != SnakeCore::State::Playing) return;
    SnakeStepResult r = core.step();
    if (r.ate) {
        if (core.score > bestScore) {
            bestScore = core.score;
            newBest = true;
            if (games::host.saveBest) games::host.saveBest(kId, bestScore);
        }
        if (loopTimer) lv_timer_set_period(loopTimer, core.stepMs());
        syncHud();
    }
    if (core.state == SnakeCore::State::Over || core.state == SnakeCore::State::Won) {
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    } else if (r.moved) {
        invalidateCell(r.oldHead);
        invalidateCell(r.newHead);
        invalidateCell(r.removedTail);
        invalidateCell(r.oldFood);
        invalidateCell(r.newFood);
    }
}

SnakeCore::Dir toSnakeDir(games::Swipe::Dir d) {
    if (d == games::Swipe::Dir::Up) return SnakeCore::Dir::Up;
    if (d == games::Swipe::Dir::Down) return SnakeCore::Dir::Down;
    if (d == games::Swipe::Dir::Left) return SnakeCore::Dir::Left;
    return SnakeCore::Dir::Right;
}

void applySwipeDir(games::Swipe::Dir d) {
    if (d == games::Swipe::Dir::None) return;
    bool wasReady = core.state == SnakeCore::State::Ready;
    core.queueDir(toSnakeDir(d));
    if (wasReady && core.state == SnakeCore::State::Playing) {
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    }
}

void onTouch(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_get_act();
    if (!in) return;
    lv_point_t pt{};
    lv_indev_get_point(in, &pt);
    if (code == LV_EVENT_PRESSED) {
        pressedNewBtn = (newBtn != nullptr && lv_event_get_target(e) == newBtn);
        suppressNewClick = false;
        newPressPt = pt;
        swipe.press(int(pt.x), int(pt.y));
        return;
    }
    if (code == LV_EVENT_PRESS_LOST) {
        swipe.cancel();
        pressedNewBtn = false;
        return;
    }
    if (code == LV_EVENT_PRESSING) {
        games::Swipe::Dir d = swipe.move(int(pt.x), int(pt.y));
        if (d != games::Swipe::Dir::None) {
            if (pressedNewBtn) suppressNewClick = true;
            applySwipeDir(d);
        }
        return;
    }
    if (code == LV_EVENT_RELEASED) {
        if (pressedNewBtn && !suppressNewClick) {
            int dx = games::Swipe::absInt(int(pt.x - newPressPt.x));
            int dy = games::Swipe::absInt(int(pt.y - newPressPt.y));
            if (dx >= games::Swipe::kDragMin || dy >= games::Swipe::kDragMin) {
                suppressNewClick = true;
                applySwipeDir(swipe.release(int(pt.x), int(pt.y)));
            } else {
                swipe.cancel();
            }
        } else {
            applySwipeDir(swipe.release(int(pt.x), int(pt.y)));
        }
        pressedNewBtn = false;
    }
}

lv_obj_t *makeBox(lv_obj_t *p, int x, int y, int w, int h, uint32_t bg, int r) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, r, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

lv_obj_t *makeLabel(lv_obj_t *p, const char *txt, const lv_font_t *font, uint32_t color) {
    lv_obj_t *o = lv_label_create(p);
    lv_label_set_text(o, txt);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, hex(color), 0);
    return o;
}

lv_obj_t *makeButton(lv_obj_t *p, const char *txt, int x, int y, int w, int h, bool primary, lv_event_cb_t cb) {
    lv_obj_t *b = makeBox(p, x, y, w, h, primary ? th.accent : th.panelHi, h / 2);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, hex(primary ? th.accentDown : th.line), LV_STATE_PRESSED);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *l = makeLabel(b, txt, h >= 32 ? &lv_font_montserrat_14 : &lv_font_montserrat_12, th.ink);
    lv_obj_center(l);
    return b;
}

void open(lv_obj_t *parent) {
    th = ui::theme;
    bestScore = games::host.loadBest ? games::host.loadBest(kId) : 0;
    lv_obj_set_style_bg_color(parent, hex(th.body), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(parent, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(parent, onTouch, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(parent, onTouch, LV_EVENT_PRESSING, nullptr);
    lv_obj_add_event_cb(parent, onTouch, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(parent, onTouch, LV_EVENT_PRESS_LOST, nullptr);

    lv_obj_t *hud = makeBox(parent, 0, 0, games::kWidth, kHudH, th.panel, 0);
    lv_obj_add_flag(hud, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_t *hudLine = makeBox(hud, 0, kHudH - 1, games::kWidth, 1, th.line, 0);
    lv_obj_clear_flag(hudLine, LV_OBJ_FLAG_CLICKABLE);
    scoreLabel = makeLabel(hud, "Score 0", &lv_font_montserrat_14, th.ink);
    lv_obj_set_pos(scoreLabel, 8, 9);
    bestLabel = makeLabel(hud, "Best 0", &lv_font_montserrat_12, th.muted);
    lv_obj_set_pos(bestLabel, 94, 11);
    newBtn = makeButton(hud, "New", 174, 4, 58, 28, false, [](lv_event_t *) {
        if (suppressNewClick) {
            suppressNewClick = false;
            return;
        }
        startNewGame();
    });
    lv_obj_add_flag(newBtn, LV_OBJ_FLAG_EVENT_BUBBLE);

    arena = lv_obj_create(parent);
    lv_obj_remove_style_all(arena);
    lv_obj_set_pos(arena, 0, kHudH);
    lv_obj_set_size(arena, games::kWidth, games::kHeight - kHudH);
    lv_obj_clear_flag(arena, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arena, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(arena, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(arena, onDraw, LV_EVENT_DRAW_MAIN, nullptr);

    startCard = makeBox(parent, 20, kHudH + 56, 200, 118, th.panel, 12);
    lv_obj_set_style_border_color(startCard, hex(th.line), 0);
    lv_obj_set_style_border_width(startCard, 2, 0);
    lv_obj_clear_flag(startCard, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *stTitle = makeLabel(startCard, "SNAKE", &lv_font_montserrat_16, th.hi);
    lv_obj_align(stTitle, LV_ALIGN_TOP_MID, 0, 14);
    lv_obj_t *stRule = makeLabel(startCard, "Swipe to steer and eat.", &lv_font_montserrat_12, th.ink);
    lv_obj_align(stRule, LV_ALIGN_TOP_MID, 0, 42);
    makeButton(startCard, "Start", 42, 68, 116, 34, true, [](lv_event_t *) {
        core.start();
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    });

    overCard = makeBox(parent, 22, kHudH + 46, 196, 142, th.panel, 12);
    lv_obj_set_style_border_color(overCard, hex(th.danger), 0);
    lv_obj_set_style_border_width(overCard, 2, 0);
    overTitle = makeLabel(overCard, "GAME OVER", &lv_font_montserrat_16, th.danger);
    lv_obj_align(overTitle, LV_ALIGN_TOP_MID, 0, 14);
    overScore = makeLabel(overCard, "Score: 0", &lv_font_montserrat_20, th.ink);
    lv_obj_align(overScore, LV_ALIGN_TOP_MID, 0, 42);
    overBest = makeLabel(overCard, "Best: 0", &lv_font_montserrat_12, th.muted);
    lv_obj_align(overBest, LV_ALIGN_TOP_MID, 0, 70);
    makeButton(overCard, "New Game", 34, 94, 128, 34, true, [](lv_event_t *) { startNewGame(); });

    loopTimer = lv_timer_create(onTick, SnakeCore::kStartMs, nullptr);
    startNewGame();
}

void close() {
    if (loopTimer) {
        lv_timer_del(loopTimer);
        loopTimer = nullptr;
    }
    scoreLabel = nullptr;
    bestLabel = nullptr;
    newBtn = nullptr;
    arena = nullptr;
    startCard = nullptr;
    overCard = nullptr;
    overTitle = nullptr;
    overScore = nullptr;
    overBest = nullptr;
    swipe.cancel();
    pressedNewBtn = false;
    suppressNewClick = false;
}

}

namespace games {

extern const App kSnakeApp = {"snake", "Snake", "1 player", open, close};

}
