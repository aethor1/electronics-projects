#include "FourCore.h"
#include "GameScene.h"

namespace games {
namespace {

Scene scene;
four::Game game;
bool started;
constexpr Box board{8, 51, 224, 192};
constexpr Box input{8, 32, 224, 230};

Box cellAt(int col, int row) { return {board.x + 32 * col, board.y + 32 * row, 32, 32}; }

void draw(const Paint &p) {
    const auto &c = scene.palette;
    if (!started) {
        scene.modal(p, "Four in a Row", "Four in a Row", "Tap a column to drop a disc");
        return;
    }
    if (game.finished()) {
        scene.modal(p, game.winner == 1 ? "You win" : game.winner == 2 ? "Player 2 wins" : "Draw",
                    game.winner == 2 ? "You win" : game.winner == 1 ? "Player 1 wins" : "Draw",
                    game.winner ? "Four in a row" : "Board full");
        return;
    }
    p.rect({0, 0, kWidth, kHeight}, c.body);
    p.rect(board, c.card, 10, c.line, 1);
    for (int row = 0; row < four::kRows; ++row)
        for (int col = 0; col < four::kCols; ++col) {
            const Box box = cellAt(col, row);
            if (!p.visible(box)) continue;
            const int player = game.cells[row][col];
            p.dot(box.x + 16, box.y + 16, 12, player == 1 ? c.hi : player == 2 ? c.danger : c.body,
                  c.panel, 2);
            if (player) p.text(box, player == 1 ? "1" : "2", c.body, player == 2);
        }
    scene.bar(p, game.turn == 1 ? "Your turn  |  Disc 1" : "Waiting  |  Disc 1", false, game.turn == 1);
    scene.bar(p, game.turn == 2 ? "Your turn  |  Disc 2" : "Waiting  |  Disc 2", true, game.turn == 2);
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
    if (!input.hit(x, y)) return;
    const int col = (x - board.x) / 32, row = game.drop(col);
    if (row < 0) return;
    if (game.finished()) scene.dirty();
    else {
        scene.dirty(cellAt(col, row));
        scene.statusDirty();
    }
}

void open(lv_obj_t *parent) {
    started = false;
    scene.open(parent, draw, tap);
}

void close() { scene.close(); }

}

extern const App kFourApp{"four", "Four in a Row", "2 players", open, close};

}

