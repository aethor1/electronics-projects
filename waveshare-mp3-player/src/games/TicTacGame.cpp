#include "TicTacCore.h"
#include "GameScene.h"

namespace games {
namespace {

Scene scene;
tictac::Game game;
bool started;
constexpr Box board{15, 42, 210, 210};

Box cellAt(int i) { return {board.x + 70 * (i % 3), board.y + 70 * (i / 3), 70, 70}; }

void draw(const Paint &p) {
    const auto &c = scene.palette;
    if (!started) {
        scene.modal(p, "Tic-Tac-Toe", "Tic-Tac-Toe", "Get three in a row");
        return;
    }
    if (game.finished()) {
        scene.modal(p, game.winner == 1 ? "You win" : game.winner == 2 ? "Player 2 wins" : "Draw",
                    game.winner == 2 ? "You win" : game.winner == 1 ? "Player 1 wins" : "Draw",
                    game.winner ? "Three in a row" : "Board full");
        return;
    }
    p.rect({0, 0, kWidth, kHeight}, c.body);
    for (int i = 0; i < 9; ++i) {
        const Box box = cellAt(i);
        if (!p.visible(box)) continue;
        p.rect({box.x + 2, box.y + 2, 66, 66}, c.panelHi, 8, c.line, 1);
        const int x = box.x + 35, y = box.y + 35;
        if (game.cells[i] == 1) {
            for (int width : {9, 5}) {
                const auto color = width == 9 ? c.body : c.hi;
                p.line(x - 16, y - 16, x + 16, y + 16, width, color);
                p.line(x + 16, y - 16, x - 16, y + 16, width, color);
            }
        } else if (game.cells[i] == 2) {
            p.dot(x, y, 22, c.danger, c.body, 2);
            p.dot(x, y, 14, c.panelHi, c.body, 2);
        }
    }
    scene.bar(p, game.turn == 1 ? "Your turn  |  X" : "Waiting  |  X", false, game.turn == 1);
    scene.bar(p, game.turn == 2 ? "Your turn  |  O" : "Waiting  |  O", true, game.turn == 2);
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
    if (!board.hit(x, y)) return;
    const int i = (y - board.y) / 70 * 3 + (x - board.x) / 70;
    if (!game.play(i)) return;
    if (game.finished()) scene.dirty();
    else {
        scene.dirty(cellAt(i));
        scene.statusDirty();
    }
}

void open(lv_obj_t *parent) {
    started = false;
    scene.open(parent, draw, tap);
}

void close() { scene.close(); }

}

extern const App kTicTacApp{"tictac", "Tic-Tac-Toe", "2 players", open, close};

}

