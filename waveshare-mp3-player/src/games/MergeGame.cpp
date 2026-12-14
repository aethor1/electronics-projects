#include "MergeCore.h"
#include "GameApi.h"
#include "Swipe.h"
#include "Theme.h"
#include <stdio.h>
#include <string.h>

namespace {

using games::MergeCore;

constexpr char kId[] = "merge";
constexpr int kHudH = 36;
constexpr int kPad = 8;
constexpr int kGap = 6;
constexpr int kTile = 47;
constexpr int kBoardSize = kPad * 2 + MergeCore::kSize * kTile + (MergeCore::kSize - 1) * kGap;
constexpr int kBoardX = (games::kWidth - kBoardSize) / 2;
constexpr int kBoardY = (games::kHeight - kHudH - kBoardSize) / 2;

ui::Theme th;
MergeCore core;
games::Swipe swipe{false};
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
lv_obj_t *keepBtn = nullptr;

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }

uint32_t seedRng() {
    if (games::host.random) return games::host.random();
    static uint32_t s = 0x2048BEEFu;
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
    setHidden(startCard, core.state != MergeCore::State::Ready);
    bool ended = core.state == MergeCore::State::Over || core.state == MergeCore::State::Won;
    setHidden(overCard, !ended);
    if (ended) {
        bool won = core.state == MergeCore::State::Won;
        setText(overTitle, won ? "2048 REACHED!" : "GAME OVER");
        lv_obj_set_style_text_color(overTitle, hex(won ? th.hi : th.danger), 0);
        lv_obj_set_style_border_color(overCard, hex(won ? th.hi : th.danger), 0);
        char buf[32];
        snprintf(buf, sizeof(buf), "Score: %u", unsigned(core.score));
        setText(overScore, buf);
        snprintf(buf, sizeof(buf), newBest ? "New Best: %u" : "Best: %u", unsigned(bestScore));
        setText(overBest, buf);
        lv_obj_set_style_text_color(overBest, hex(newBest ? th.hi : th.muted), 0);
        setHidden(keepBtn, !won);
        lv_obj_set_height(overCard, won ? 174 : 142);
        lv_obj_set_y(overCard, kHudH + (won ? 34 : 46));
    }
}

void invalidateMask(uint16_t mask) {
    if (!arena || mask == 0) return;
    lv_area_t base;
    lv_obj_get_coords(arena, &base);
    for (int i = 0; i < MergeCore::kCells; ++i) {
        if ((mask & uint16_t(1u << i)) == 0) continue;
        int r = i / MergeCore::kSize;
        int c = i % MergeCore::kSize;
        lv_area_t a;
        a.x1 = lv_coord_t(base.x1 + kBoardX + kPad + c * (kTile + kGap));
        a.y1 = lv_coord_t(base.y1 + kBoardY + kPad + r * (kTile + kGap));
        a.x2 = lv_coord_t(a.x1 + kTile - 1);
        a.y2 = lv_coord_t(a.y1 + kTile - 1);
        lv_obj_invalidate_area(arena, &a);
    }
}

void startNewGame() {
    core.reset(seedRng());
    newBest = false;
    swipe.cancel();
    pressedNewBtn = false;
    suppressNewClick = false;
    syncHud();
    syncOverlays();
    if (arena) lv_obj_invalidate(arena);
}

struct TileStyle {
    uint32_t bg;
    uint32_t fg;
    uint32_t border;
};

TileStyle styleFor(uint16_t v) {
    switch (v) {
        case 2: return {th.panelHi, th.ink, th.hi};
        case 4: return {th.card, th.cardInk, th.hi};
        case 8: return {th.cardMid, th.cardInk, th.ink};
        case 16: return {th.accent, th.cardInk, th.ink};
        case 32: return {0x9C27B0, 0xFFFFFF, th.ink};
        case 64: return {th.danger, 0xFFFFFF, th.ink};
        case 128: return {0xD97706, 0xFFFFFF, th.ink};
        case 256: return {0xEAB308, 0x1A102B, th.ink};
        case 512: return {0x10B981, 0x0B1F1A, th.ink};
        case 1024: return {0x06B6D4, 0x081C24, th.ink};
        default: return {th.hi, th.body, th.ink};
    }
}

const lv_font_t *fontFor(uint16_t v) {
    if (v >= 1000) return &lv_font_montserrat_14;
    if (v >= 100) return &lv_font_montserrat_16;
    return &lv_font_montserrat_20;
}

void onDraw(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t base;
    lv_obj_get_coords(arena, &base);
    int ox = base.x1 + kBoardX;
    int oy = base.y1 + kBoardY;

    lv_draw_rect_dsc_t board;
    lv_draw_rect_dsc_init(&board);
    board.bg_color = hex(th.panel);
    board.bg_opa = LV_OPA_COVER;
    board.border_color = hex(th.line);
    board.border_width = 2;
    board.radius = 10;
    lv_area_t ba{lv_coord_t(ox), lv_coord_t(oy),
                 lv_coord_t(ox + kBoardSize - 1), lv_coord_t(oy + kBoardSize - 1)};
    lv_draw_rect(ctx, &board, &ba);

    for (int r = 0; r < MergeCore::kSize; ++r) {
        for (int c = 0; c < MergeCore::kSize; ++c) {
            uint16_t val = core.cells[r * MergeCore::kSize + c];
            int tx = ox + kPad + c * (kTile + kGap);
            int ty = oy + kPad + r * (kTile + kGap);
            lv_area_t ta{lv_coord_t(tx), lv_coord_t(ty),
                         lv_coord_t(tx + kTile - 1), lv_coord_t(ty + kTile - 1)};

            lv_draw_rect_dsc_t tile;
            lv_draw_rect_dsc_init(&tile);
            tile.bg_opa = LV_OPA_COVER;
            tile.radius = 6;
            tile.border_width = 1;
            if (val == 0) {
                tile.bg_color = hex(th.body);
                tile.border_color = hex(th.line);
                lv_draw_rect(ctx, &tile, &ta);
            } else {
                TileStyle st = styleFor(val);
                tile.bg_color = hex(st.bg);
                tile.border_color = hex(st.border);
                lv_draw_rect(ctx, &tile, &ta);

                char num[8];
                snprintf(num, sizeof(num), "%u", unsigned(val));
                const lv_font_t *f = fontFor(val);
                lv_draw_label_dsc_t lbl;
                lv_draw_label_dsc_init(&lbl);
                lbl.color = hex(st.fg);
                lbl.font = f;
                lbl.align = LV_TEXT_ALIGN_CENTER;
                int lh = int(lv_font_get_line_height(f));
                int ly = ty + (kTile - lh) / 2;
                lv_area_t la{lv_coord_t(tx), lv_coord_t(ly),
                             lv_coord_t(tx + kTile - 1), lv_coord_t(ly + lh)};
                lv_draw_label(ctx, &lbl, &la, num, nullptr);
            }
        }
    }
}

void applySwipe(MergeCore::Dir d) {
    bool wasReady = core.state == MergeCore::State::Ready;
    bool moved = core.swipe(d);
    if (wasReady && core.state != MergeCore::State::Ready) {
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    }
    if (!moved) return;
    if (core.score > bestScore) {
        bestScore = core.score;
        newBest = true;
        if (games::host.saveBest) games::host.saveBest(kId, bestScore);
    }
    syncHud();
    if (core.state == MergeCore::State::Over || core.state == MergeCore::State::Won) {
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    } else {
        invalidateMask(core.lastDirtyMask);
    }
}

MergeCore::Dir toMergeDir(games::Swipe::Dir d) {
    if (d == games::Swipe::Dir::Up) return MergeCore::Dir::Up;
    if (d == games::Swipe::Dir::Down) return MergeCore::Dir::Down;
    if (d == games::Swipe::Dir::Left) return MergeCore::Dir::Left;
    return MergeCore::Dir::Right;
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
            applySwipe(toMergeDir(d));
        }
        return;
    }
    if (code == LV_EVENT_RELEASED) {
        if (pressedNewBtn && !suppressNewClick) {
            int dx = games::Swipe::absInt(int(pt.x - newPressPt.x));
            int dy = games::Swipe::absInt(int(pt.y - newPressPt.y));
            if (dx >= games::Swipe::kDragMin || dy >= games::Swipe::kDragMin) {
                suppressNewClick = true;
                games::Swipe::Dir d = swipe.release(int(pt.x), int(pt.y));
                if (d != games::Swipe::Dir::None) applySwipe(toMergeDir(d));
            } else {
                swipe.cancel();
            }
        } else {
            games::Swipe::Dir d = swipe.release(int(pt.x), int(pt.y));
            if (d != games::Swipe::Dir::None) applySwipe(toMergeDir(d));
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

    startCard = makeBox(parent, 16, kHudH + 56, 208, 118, th.panel, 12);
    lv_obj_set_style_border_color(startCard, hex(th.line), 0);
    lv_obj_set_style_border_width(startCard, 2, 0);
    lv_obj_clear_flag(startCard, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *stTitle = makeLabel(startCard, "2048", &lv_font_montserrat_16, th.hi);
    lv_obj_align(stTitle, LV_ALIGN_TOP_MID, 0, 14);
    lv_obj_t *stRule = makeLabel(startCard, "Swipe to merge matching tiles.", &lv_font_montserrat_12, th.ink);
    lv_obj_align(stRule, LV_ALIGN_TOP_MID, 0, 42);
    makeButton(startCard, "Start", 46, 68, 116, 34, true, [](lv_event_t *) {
        core.start();
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    });

    overCard = makeBox(parent, 18, kHudH + 34, 204, 174, th.panel, 12);
    lv_obj_set_style_border_color(overCard, hex(th.danger), 0);
    lv_obj_set_style_border_width(overCard, 2, 0);
    overTitle = makeLabel(overCard, "GAME OVER", &lv_font_montserrat_16, th.danger);
    lv_obj_align(overTitle, LV_ALIGN_TOP_MID, 0, 14);
    overScore = makeLabel(overCard, "Score: 0", &lv_font_montserrat_20, th.ink);
    lv_obj_align(overScore, LV_ALIGN_TOP_MID, 0, 40);
    overBest = makeLabel(overCard, "Best: 0", &lv_font_montserrat_12, th.muted);
    lv_obj_align(overBest, LV_ALIGN_TOP_MID, 0, 68);
    makeButton(overCard, "New Game", 38, 92, 128, 34, true, [](lv_event_t *) { startNewGame(); });
    keepBtn = makeButton(overCard, "Keep Going", 38, 132, 128, 30, false, [](lv_event_t *) {
        core.keepPlaying();
        syncOverlays();
        if (arena) lv_obj_invalidate(arena);
    });

    startNewGame();
}

void close() {
    scoreLabel = nullptr;
    bestLabel = nullptr;
    newBtn = nullptr;
    arena = nullptr;
    startCard = nullptr;
    overCard = nullptr;
    overTitle = nullptr;
    overScore = nullptr;
    overBest = nullptr;
    keepBtn = nullptr;
    swipe.cancel();
    pressedNewBtn = false;
    suppressNewClick = false;
}

}

namespace games {

extern const App kMergeApp = {"merge", "2048", "1 player", open, close};

}
