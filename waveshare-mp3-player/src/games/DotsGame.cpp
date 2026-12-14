#include "DotsCore.h"
#include "GameScene.h"
#include <cstdio>

namespace games {
namespace {

Scene scene;
dots::Game game;
bool started;
constexpr int x0 = 20, y0 = 47, gap = 40;

Box edgeBox(int i, int half) {
    if (i < dots::kSideEdges) {
        const int x = x0 + i % dots::kSize * gap, y = y0 + i / dots::kSize * gap;
        return {x, y - half, gap + 1, 2 * half + 1};
    }
    i -= dots::kSideEdges;
    const int x = x0 + i % (dots::kSize + 1) * gap, y = y0 + i / (dots::kSize + 1) * gap;
    return {x - half, y, 2 * half + 1, gap + 1};
}

Box boxAt(int i) {
    return {x0 + i % dots::kSize * gap + 5, y0 + i / dots::kSize * gap + 5, gap - 9, gap - 9};
}

uint32_t tone(int player) {
    return player == 1 ? scene.palette.hi : scene.palette.danger;
}

void draw(const Paint &p) {
    const auto &c = scene.palette;
    if (!started) {
        scene.modal(p, "Dots & Boxes", "Dots & Boxes", "Close a box for an extra turn");
        return;
    }
    if (game.finished()) {
        const int winner = game.winner();
        char score[2][28];
        for (int i : {0, 1})
            snprintf(score[i], sizeof(score[i]), "You %d  |  %d Rival", game.score[i], game.score[1 - i]);
        scene.modal(p, winner == 1 ? "You win" : "Player 2 wins",
                    winner == 2 ? "You win" : "Player 1 wins", score[0], false, score[1]);
        return;
    }
    p.rect({0, 0, kWidth, kHeight}, c.body);
    p.rect({9, 36, 222, 222}, c.panel, 10);
    for (int i = 0; i < dots::kSize * dots::kSize; ++i) {
        const int owner = game.boxes[i];
        if (!owner) continue;
        const Box box = boxAt(i);
        p.rect(box, tone(owner), 5, c.body, 1);
        p.text(box, owner == 1 ? "1" : "2", c.body, owner == 2);
    }
    for (int i = 0; i < dots::kEdges; ++i) {
        const int owner = game.edges[i];
        const Box box = edgeBox(i, owner ? 2 : 0);
        p.rect(box, owner ? tone(owner) : c.line);
    }
    for (int y = 0; y <= dots::kSize; ++y)
        for (int x = 0; x <= dots::kSize; ++x)
            p.dot(x0 + x * gap, y0 + y * gap, 3, c.ink, c.body, 1);
    for (bool top : {false, true}) {
        const bool active = game.turn == (top ? 2 : 1);
        char status[28];
        snprintf(status, sizeof(status), "%s  |  %d boxes", active ? "Your turn" : "Waiting", game.score[top]);
        scene.bar(p, status, top, active);
    }
}

void tap(int x, int y) {
    if (!started || game.finished()) {
        if (Scene::either(Scene::newButton, x, y)) {
            game = {};
            started = true;
            scene.dirty();
        }
        return;
    }
    int edge = -1, distance = 15;
    for (int i = 0; i < dots::kEdges; ++i) {
        const auto hit = edgeBox(i, 14);
        if (!hit.hit(x, y)) continue;
        const bool horizontal = i < dots::kSideEdges;
        const int along = horizontal ? x - hit.x : y - hit.y;
        const int across = horizontal ? y - hit.y - 14 : x - hit.x - 14;
        if (along < 5 || along > gap - 5) continue;
        const int d = std::abs(across);
        if (d < distance) {
            distance = d;
            edge = i;
        }
    }
    const auto before = game;
    if (!game.play(edge)) return;
    if (game.finished()) {
        scene.dirty();
        return;
    }
    scene.dirty(edgeBox(edge, 2));
    for (int i = 0; i < dots::kSize * dots::kSize; ++i)
        if (before.boxes[i] != game.boxes[i]) scene.dirty(boxAt(i));
    scene.statusDirty();
}

void open(lv_obj_t *parent) {
    started = false;
    scene.open(parent, draw, tap);
}

void close() { scene.close(); }

}

extern const App kDotsApp{"dots", "Dots & Boxes", "2 players", open, close};

}

