#include "FlapCore.h"
#include "GameApi.h"
#include "Theme.h"
#include <stdio.h>
#include <string.h>

namespace {

using games::FlapCore;
using games::FlapGate;

constexpr char kId[] = "flappy";
constexpr int kHudH = 36;

ui::Theme th;
FlapCore core;
uint32_t bestScore = 0;
bool newBest = false;
int prevNoteY = FlapCore::kSkyH / 2;
int prevGateX[FlapCore::kMaxGates]{};
uint32_t lastStepTick = 0;

lv_obj_t *root = nullptr;
lv_obj_t *scoreLabel = nullptr;
lv_obj_t *bestLabel = nullptr;
lv_obj_t *canvas = nullptr;
lv_obj_t *startCard = nullptr;
lv_obj_t *overCard = nullptr;
lv_obj_t *overScore = nullptr;
lv_obj_t *overBest = nullptr;
lv_timer_t *loopTimer = nullptr;

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }

uint32_t seedRng() {
    if (games::host.random) return games::host.random();
    static uint32_t s = 0x51A7BEEFu;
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
    setHidden(startCard, core.state != FlapCore::State::Ready);
    setHidden(overCard, core.state != FlapCore::State::Over);
    if (core.state == FlapCore::State::Over) {
        char buf[32];
        snprintf(buf, sizeof(buf), "Score: %u", unsigned(core.score));
        setText(overScore, buf);
        snprintf(buf, sizeof(buf), newBest ? "New Best: %u" : "Best: %u", unsigned(bestScore));
        setText(overBest, buf);
        lv_obj_set_style_text_color(overBest, hex(newBest ? th.hi : th.muted), 0);
    }
}

void snapshotPrev() {
    prevNoteY = core.notePxY();
    for (int i = 0; i < FlapCore::kMaxGates; ++i) {
        prevGateX[i] = int(core.gates[i].x / FlapCore::kScale);
    }
}

void startNewGame() {
    core.reset(seedRng());
    newBest = false;
    lastStepTick = lv_tick_get();
    if (loopTimer) lv_timer_reset(loopTimer);
    snapshotPrev();
    syncHud();
    syncOverlays();
    if (canvas) lv_obj_invalidate(canvas);
}

void invalidateRect(const lv_area_t &base, int x1, int y1, int x2, int y2) {
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 >= FlapCore::kFieldW) x2 = FlapCore::kFieldW - 1;
    if (y2 >= FlapCore::kSkyH) y2 = FlapCore::kSkyH - 1;
    if (x1 > x2 || y1 > y2) return;
    lv_area_t a;
    a.x1 = lv_coord_t(base.x1 + x1);
    a.y1 = lv_coord_t(base.y1 + y1);
    a.x2 = lv_coord_t(base.x1 + x2);
    a.y2 = lv_coord_t(base.y1 + y2);
    lv_obj_invalidate_area(canvas, &a);
}

void invalidateGateBar(const lv_area_t &base, int px, int cx, int y1, int y2) {
    if (y2 <= y1) return;
    int topY = y1;
    int botY = y2 - 1;
    int leftEnd = px + 1;
    int rightStart = cx + FlapCore::kGateW - 2;
    if (leftEnd + 1 >= rightStart) {
        invalidateRect(base, cx - 2, topY, px + FlapCore::kGateW + 1, botY);
    } else {
        invalidateRect(base, cx - 2, topY, leftEnd, botY);
        invalidateRect(base, rightStart, topY, px + FlapCore::kGateW + 1, botY);
    }
}

void invalidateMoved() {
    if (!canvas) return;
    lv_area_t base;
    lv_obj_get_coords(canvas, &base);
    int ny = core.notePxY();
    if (ny != prevNoteY) {
        int topY = (prevNoteY < ny ? prevNoteY : ny) - 20;
        int botY = (prevNoteY > ny ? prevNoteY : ny) + 8;
        invalidateRect(base, FlapCore::kNoteX - 10, topY, FlapCore::kNoteX + 16, botY);
    }

    for (int i = 0; i < FlapCore::kMaxGates; ++i) {
        int cx = int(core.gates[i].x / FlapCore::kScale);
        int px = prevGateX[i];
        if (cx == px) continue;
        if (cx > px) {
            invalidateRect(base, px - 2, 0, px + FlapCore::kGateW + 1, FlapCore::kSkyH - 1);
            invalidateRect(base, cx - 2, 0, cx + FlapCore::kGateW + 1, FlapCore::kSkyH - 1);
            continue;
        }
        int topH = core.gates[i].gapY - core.gates[i].gapH / 2;
        int botY = core.gates[i].gapY + core.gates[i].gapH / 2;
        invalidateGateBar(base, px, cx, 0, topH);
        invalidateGateBar(base, px, cx, botY, FlapCore::kSkyH);
    }
}

void drawGateBar(lv_draw_ctx_t *ctx, int ox, int oy, int x, int y1, int y2, bool capBottom) {
    if (y2 <= y1) return;
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = hex(th.card);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.border_color = hex(th.hi);
    dsc.border_width = 2;
    dsc.border_opa = LV_OPA_COVER;
    dsc.radius = 0;

    lv_area_t body;
    body.x1 = lv_coord_t(ox + x);
    body.x2 = lv_coord_t(ox + x + FlapCore::kGateW - 1);
    body.y1 = lv_coord_t(oy + y1);
    body.y2 = lv_coord_t(oy + y2 - 1);
    lv_draw_rect(ctx, &dsc, &body);

    lv_draw_rect_dsc_t seg;
    lv_draw_rect_dsc_init(&seg);
    seg.bg_color = hex(th.cardMid);
    seg.bg_opa = LV_OPA_COVER;
    seg.radius = 0;
    for (int sy = y1 + 8; sy + 4 < y2 - 8; sy += 10) {
        lv_area_t s;
        s.x1 = lv_coord_t(ox + x + 2);
        s.x2 = lv_coord_t(ox + x + FlapCore::kGateW - 3);
        s.y1 = lv_coord_t(oy + sy);
        s.y2 = lv_coord_t(oy + sy + 3);
        lv_draw_rect(ctx, &seg, &s);
    }

    lv_draw_rect_dsc_t cap;
    lv_draw_rect_dsc_init(&cap);
    cap.bg_color = hex(th.accent);
    cap.bg_opa = LV_OPA_COVER;
    cap.border_color = hex(th.ink);
    cap.border_width = 1;
    cap.radius = 2;
    lv_area_t ca;
    ca.x1 = lv_coord_t(ox + x - 2);
    ca.x2 = lv_coord_t(ox + x + FlapCore::kGateW + 1);
    if (capBottom) {
        ca.y1 = lv_coord_t(oy + y2 - 8);
        ca.y2 = lv_coord_t(oy + y2 - 1);
    } else {
        ca.y1 = lv_coord_t(oy + y1);
        ca.y2 = lv_coord_t(oy + y1 + 7);
    }
    lv_draw_rect(ctx, &cap, &ca);
}

void drawNote(lv_draw_ctx_t *ctx, int ox, int oy, int cx, int cy) {
    lv_draw_rect_dsc_t stem;
    lv_draw_rect_dsc_init(&stem);
    stem.bg_color = hex(th.ink);
    stem.bg_opa = LV_OPA_COVER;
    stem.radius = 1;
    lv_area_t st;
    st.x1 = lv_coord_t(ox + cx + 4);
    st.x2 = lv_coord_t(ox + cx + 7);
    st.y1 = lv_coord_t(oy + cy - 20);
    st.y2 = lv_coord_t(oy + cy + 2);
    lv_draw_rect(ctx, &stem, &st);

    lv_draw_rect_dsc_t flag;
    lv_draw_rect_dsc_init(&flag);
    flag.bg_color = hex(th.hi);
    flag.bg_opa = LV_OPA_COVER;
    flag.border_color = hex(th.ink);
    flag.border_width = 1;
    flag.radius = 2;
    lv_area_t f1;
    f1.x1 = lv_coord_t(ox + cx + 6);
    f1.x2 = lv_coord_t(ox + cx + 15);
    f1.y1 = lv_coord_t(oy + cy - 20);
    f1.y2 = lv_coord_t(oy + cy - 14);
    lv_draw_rect(ctx, &flag, &f1);

    lv_area_t f2;
    f2.x1 = lv_coord_t(ox + cx + 10);
    f2.x2 = lv_coord_t(ox + cx + 16);
    f2.y1 = lv_coord_t(oy + cy - 15);
    f2.y2 = lv_coord_t(oy + cy - 9);
    lv_draw_rect(ctx, &flag, &f2);

    lv_draw_rect_dsc_t head;
    lv_draw_rect_dsc_init(&head);
    head.bg_color = hex(th.accent);
    head.bg_opa = LV_OPA_COVER;
    head.border_color = hex(th.ink);
    head.border_width = 2;
    head.border_opa = LV_OPA_COVER;
    head.radius = LV_RADIUS_CIRCLE;
    lv_area_t hd;
    hd.x1 = lv_coord_t(ox + cx - 10);
    hd.x2 = lv_coord_t(ox + cx + 8);
    hd.y1 = lv_coord_t(oy + cy - 6);
    hd.y2 = lv_coord_t(oy + cy + 8);
    lv_draw_rect(ctx, &head, &hd);

    lv_draw_rect_dsc_t glint;
    lv_draw_rect_dsc_init(&glint);
    glint.bg_color = hex(th.ink);
    glint.bg_opa = LV_OPA_80;
    glint.radius = LV_RADIUS_CIRCLE;
    lv_area_t gl;
    gl.x1 = lv_coord_t(ox + cx - 6);
    gl.x2 = lv_coord_t(ox + cx - 2);
    gl.y1 = lv_coord_t(oy + cy - 3);
    gl.y2 = lv_coord_t(oy + cy);
    lv_draw_rect(ctx, &glint, &gl);
}

void onDraw(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    const lv_area_t *clip = ctx->clip_area;
    lv_area_t base;
    lv_obj_get_coords(canvas, &base);
    int ox = base.x1;
    int oy = base.y1;

    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = hex(th.body);
    bg.bg_opa = LV_OPA_COVER;
    lv_draw_rect(ctx, &bg, &base);

    lv_draw_rect_dsc_t staff;
    lv_draw_rect_dsc_init(&staff);
    staff.bg_color = hex(th.panel);
    staff.bg_opa = LV_OPA_COVER;
    for (int i = 0; i < 5; ++i) {
        int sy = oy + 68 + i * 24;
        if (clip && (sy + 1 < clip->y1 || sy > clip->y2)) continue;
        lv_area_t ln{lv_coord_t(ox), lv_coord_t(sy), lv_coord_t(ox + FlapCore::kFieldW - 1), lv_coord_t(sy + 1)};
        lv_draw_rect(ctx, &staff, &ln);
    }

    for (int i = 0; i < FlapCore::kMaxGates; ++i) {
        int gx = int(core.gates[i].x / FlapCore::kScale);
        if (gx + FlapCore::kGateW < -4 || gx > FlapCore::kFieldW + 4) continue;
        if (clip && (ox + gx + FlapCore::kGateW + 1 < clip->x1 || ox + gx - 2 > clip->x2)) continue;
        int topH = core.gates[i].gapY - core.gates[i].gapH / 2;
        int botY = core.gates[i].gapY + core.gates[i].gapH / 2;
        if (!clip || oy + topH - 1 >= clip->y1) drawGateBar(ctx, ox, oy, gx, 0, topH, true);
        if (!clip || oy + botY <= clip->y2) drawGateBar(ctx, ox, oy, gx, botY, FlapCore::kSkyH, false);
    }

    if (!clip || oy + FlapCore::kSkyH <= clip->y2) {
        lv_draw_rect_dsc_t gnd;
        lv_draw_rect_dsc_init(&gnd);
        gnd.bg_color = hex(th.panel);
        gnd.bg_opa = LV_OPA_COVER;
        lv_area_t ga{lv_coord_t(ox), lv_coord_t(oy + FlapCore::kSkyH),
                     lv_coord_t(ox + FlapCore::kFieldW - 1), lv_coord_t(oy + FlapCore::kFieldH - 1)};
        lv_draw_rect(ctx, &gnd, &ga);

        lv_draw_rect_dsc_t topLine;
        lv_draw_rect_dsc_init(&topLine);
        topLine.bg_color = hex(th.line);
        topLine.bg_opa = LV_OPA_COVER;
        lv_area_t tl{lv_coord_t(ox), lv_coord_t(oy + FlapCore::kSkyH),
                     lv_coord_t(ox + FlapCore::kFieldW - 1), lv_coord_t(oy + FlapCore::kSkyH + 1)};
        lv_draw_rect(ctx, &topLine, &tl);
    }

    int ny = core.notePxY();
    if (!clip || !(ox + FlapCore::kNoteX + 16 < clip->x1 || ox + FlapCore::kNoteX - 10 > clip->x2 ||
                   oy + ny + 8 < clip->y1 || oy + ny - 20 > clip->y2)) {
        drawNote(ctx, ox, oy, FlapCore::kNoteX, ny);
    }
}

void stepAndRender(int steps, bool forceFull) {
    if (steps <= 0) return;
    snapshotPrev();
    uint32_t oldScore = core.score;
    for (int i = 0; i < steps && core.state == FlapCore::State::Playing; ++i) {
        core.step();
    }
    if (core.score != oldScore) {
        if (core.score > bestScore) {
            bestScore = core.score;
            newBest = true;
            if (games::host.saveBest) games::host.saveBest(kId, bestScore);
        }
        syncHud();
    }
    if (core.state == FlapCore::State::Over || forceFull) {
        syncOverlays();
        if (canvas) lv_obj_invalidate(canvas);
    } else {
        invalidateMoved();
    }
}

void onTick(lv_timer_t *) {
    if (core.state != FlapCore::State::Playing) {
        lastStepTick = lv_tick_get();
        return;
    }
    uint32_t now = lv_tick_get();
    uint32_t elapsed = lv_tick_elaps(lastStepTick);
    int steps = FlapCore::stepsForElapsed(elapsed);
    if (steps <= 0) return;
    if (elapsed >= uint32_t(FlapCore::kMaxCatchUpSteps + 1) * FlapCore::kStepMs) {
        lastStepTick = now;
    } else {
        lastStepTick += uint32_t(steps) * FlapCore::kStepMs;
    }
    stepAndRender(steps, false);
}

void onTap(lv_event_t *) {
    if (core.state == FlapCore::State::Over) return;
    bool wasReady = core.state == FlapCore::State::Ready;
    core.flap();
    lastStepTick = lv_tick_get();
    if (loopTimer) lv_timer_reset(loopTimer);
    stepAndRender(1, wasReady);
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
    root = parent;
    lv_obj_set_style_bg_color(parent, hex(th.body), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hud = makeBox(parent, 0, 0, games::kWidth, kHudH, th.panel, 0);
    makeBox(hud, 0, kHudH - 1, games::kWidth, 1, th.line, 0);
    scoreLabel = makeLabel(hud, "Score 0", &lv_font_montserrat_14, th.ink);
    lv_obj_set_pos(scoreLabel, 8, 9);
    bestLabel = makeLabel(hud, "Best 0", &lv_font_montserrat_12, th.muted);
    lv_obj_set_pos(bestLabel, 94, 11);
    makeButton(hud, "New", 174, 4, 58, 28, false, [](lv_event_t *) { startNewGame(); });

    canvas = lv_obj_create(parent);
    lv_obj_remove_style_all(canvas);
    lv_obj_set_pos(canvas, 0, kHudH);
    lv_obj_set_size(canvas, FlapCore::kFieldW, FlapCore::kFieldH);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(canvas, onDraw, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(canvas, onTap, LV_EVENT_PRESSED, nullptr);

    startCard = makeBox(parent, 18, kHudH + 54, 204, 118, th.panel, 12);
    lv_obj_set_style_border_color(startCard, hex(th.line), 0);
    lv_obj_set_style_border_width(startCard, 2, 0);
    lv_obj_clear_flag(startCard, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *stTitle = makeLabel(startCard, "FLAPPY NOTE", &lv_font_montserrat_16, th.hi);
    lv_obj_align(stTitle, LV_ALIGN_TOP_MID, 0, 14);
    lv_obj_t *stRule = makeLabel(startCard, "Tap to flap through gaps.", &lv_font_montserrat_12, th.ink);
    lv_obj_align(stRule, LV_ALIGN_TOP_MID, 0, 42);
    lv_obj_t *flyBtn = makeButton(startCard, "Tap to Fly", 44, 68, 116, 34, true, nullptr);
    lv_obj_add_event_cb(flyBtn, onTap, LV_EVENT_PRESSED, nullptr);

    overCard = makeBox(parent, 22, kHudH + 46, 196, 142, th.panel, 12);
    lv_obj_set_style_border_color(overCard, hex(th.danger), 0);
    lv_obj_set_style_border_width(overCard, 2, 0);
    lv_obj_t *ovTitle = makeLabel(overCard, "GAME OVER", &lv_font_montserrat_16, th.danger);
    lv_obj_align(ovTitle, LV_ALIGN_TOP_MID, 0, 14);
    overScore = makeLabel(overCard, "Score: 0", &lv_font_montserrat_20, th.ink);
    lv_obj_align(overScore, LV_ALIGN_TOP_MID, 0, 42);
    overBest = makeLabel(overCard, "Best: 0", &lv_font_montserrat_12, th.muted);
    lv_obj_align(overBest, LV_ALIGN_TOP_MID, 0, 70);
    makeButton(overCard, "New Game", 34, 94, 128, 34, true, [](lv_event_t *) { startNewGame(); });

    loopTimer = lv_timer_create(onTick, FlapCore::kStepMs, nullptr);
    startNewGame();
}

void close() {
    if (loopTimer) {
        lv_timer_del(loopTimer);
        loopTimer = nullptr;
    }
    root = nullptr;
    scoreLabel = nullptr;
    bestLabel = nullptr;
    canvas = nullptr;
    startCard = nullptr;
    overCard = nullptr;
    overScore = nullptr;
    overBest = nullptr;
}

}

namespace games {

extern const App kFlapApp = {"flappy", "Flappy Note", "1 player", open, close};

}
