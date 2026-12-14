#include "ChessCore.h"
#include "GameScene.h"
#include <new>

namespace games {
namespace {

Scene scene;
chess::Game *game;
int selected, promoteTo;

constexpr Box board{8, 35, 224, 224};
constexpr Box promotion{12, 104, 216, 86};
constexpr chess::Piece choices[] = {chess::kQueen, chess::kRook, chess::kBishop, chess::kKnight};
constexpr uint32_t silhouettes[][20] = {
    {0,0,0,0x0380,0x07c0,0x0fe0,0x0fe0,0x0fe0,0x07c0,0x0380,
     0x07c0,0x07c0,0x07c0,0x0fe0,0x0fe0,0x1ff0,0x3ff8,0x3ff8,0,0},
    {0,0,0x1400,0x1e00,0x1f00,0x3f80,0x7dc0,0x7fc0,0x7fe0,0x37e0,
     0x03e0,0x07e0,0x0fe0,0x1fc0,0x1fc0,0x3fe0,0x3ff0,0x3ff0,0,0},
    {0,0x0100,0x0380,0x0380,0x0100,0x03c0,0x07a0,0x0f60,0x1ee0,0x1fc0,
     0x0f80,0x0380,0x07c0,0x07c0,0x0fe0,0x1ff0,0x3ff8,0x3ff8,0,0},
    {0,0,0,0x762e,0x762e,0x7ffe,0x7ffe,0x3ffc,0x1ff8,0x0ff0,
     0x0ff0,0x0ff0,0x0ff0,0x1ff8,0x1ff8,0x3ffc,0x7ffe,0x7ffe,0,0},
    {0,0,0x0380,0x0380,0x6110,0x71c6,0x79ce,0x3fde,0x3ffc,0x1ff8,
     0x1ff8,0x0ff0,0x0ff0,0x0ff0,0x1ff8,0x1ff8,0x3ffc,0x3ffc,0,0},
    {0,0x0380,0x0380,0x0fe0,0x0fe0,0x0380,0x0380,0x0380,0x1ff0,0x3ff8,
     0x3ff8,0x3ff8,0x3ff8,0x1ff0,0x0fe0,0x1ff0,0x3ff8,0x3ff8,0,0}
};

Box tile(int square) {
    return {board.x + 28 * chess::fileOf(square), board.y + 28 * (7 - chess::rankOf(square)), 28, 28};
}

void piece(const Paint &p, Box cell, int value) {
    const Box icon{cell.x + (cell.w - 20) / 2, cell.y + (cell.h - 20) / 2, 20, 20};
    if (!p.visible(icon)) return;
    const auto &rows = silhouettes[chess::kindOf(value) - 1];
    uint8_t shape[400], outline[400];
    for (int y = 0; y < 20; ++y) {
        const uint32_t row = rows[y];
        const uint32_t edge = row | (row << 1) | (row >> 1) |
                              (y ? rows[y - 1] : 0) | (y < 19 ? rows[y + 1] : 0);
        for (int x = 0; x < 20; ++x) {
            const int i = value > 0 ? y * 20 + x : 399 - (y * 20 + x);
            const uint32_t bit = (1u << 18) >> x;
            shape[i] = (row & bit) ? 255 : 0;
            outline[i] = (edge & bit) ? 255 : 0;
        }
    }
    const auto &c = scene.palette;
    p.mask(icon, outline, value > 0 ? c.body : c.ink);
    p.mask(icon, shape, value > 0 ? c.ink : c.panel);
}

enum Mark { Last = 1, Picked = 2, Target = 4, Checked = 8 };
struct Tile {
    int8_t piece;
    uint8_t mark;
};
struct BoardView {
    Tile cells[64];
};

BoardView view() {
    BoardView v{};
    for (int i = 0; i < 64; ++i) v.cells[i].piece = game->now.board[i];
    if (!game->past.empty()) {
        const auto m = game->past.back().move;
        v.cells[m.from].mark |= Last;
        v.cells[m.to].mark |= Last;
    }
    if (game->check()) v.cells[game->now.king[game->now.white ? 0 : 1]].mark |= Checked;
    if (selected >= 0) {
        v.cells[selected].mark |= Picked;
        for (int i = 0; i < game->legal.count; ++i) {
            const auto m = game->legal.items[i];
            if (m.from == selected) v.cells[m.to].mark |= Target;
        }
    }
    return v;
}

void dirtyChanges(const BoardView &before) {
    const auto after = view();
    for (int i = 0; i < 64; ++i)
        if (before.cells[i].piece != after.cells[i].piece || before.cells[i].mark != after.cells[i].mark)
            scene.dirty(tile(i));
}

const char *reason(chess::Result result) {
    switch (result) {
        case chess::Result::Stalemate: return "Stalemate";
        case chess::Result::FiftyMoves: return "50 moves per side";
        case chess::Result::Repetition: return "Threefold repetition";
        case chess::Result::Material: return "Insufficient material";
        default: return "Checkmate";
    }
}

Box choice(int i, bool white) {
    return Box{24 + i * 49, 137, 45, 42}.facing(!white);
}

void draw(const Paint &p) {
    const auto &c = scene.palette;
    if (!game) {
        scene.modal(p, "Chess", "Chess", "Checkmate the king");
        return;
    }
    const auto result = game->result;
    if (result != chess::Result::Playing) {
        const bool white = result == chess::Result::WhiteMates, black = result == chess::Result::BlackMates;
        scene.modal(p, white ? "You win" : black ? "Player 2 wins" : "Draw",
                    black ? "You win" : white ? "Player 1 wins" : "Draw", reason(result), !game->past.empty());
        return;
    }
    p.rect({0, 0, kWidth, kHeight}, c.body);
    const auto v = view();
    for (int sq = 0; sq < 64; ++sq) {
        const auto cell = tile(sq);
        if (!p.visible(cell)) continue;
        const auto [value, mark] = v.cells[sq];
        const bool light = (chess::fileOf(sq) + chess::rankOf(sq)) & 1;
        const bool framed = mark & (Picked | Checked | Target);
        const uint32_t bg = mark & Last ? (light ? c.cardDim : c.accentDown) : (light ? c.cardMid : c.panelHi);
        p.rect(cell, bg, 0, mark & Checked ? c.danger : c.hi, framed && (value || (mark & Picked)) ? 2 : 0);
        if (value) piece(p, cell, value);
        if (mark & Target) {
            const int offset = value ? 5 : 14;
            p.dot(cell.x + offset, cell.y + offset, value ? 2 : 3, c.ink, c.body, 1);
        }
    }
    const bool white = game->now.white, check = game->check();
    scene.bar(p, white ? (check ? "White in check" : "White to move") : "White", false, white, true);
    scene.bar(p, !white ? (check ? "Black in check" : "Black to move") : "Black", true, !white, true);
    if (promoteTo < 0) return;
    p.rect(promotion, c.panel, 10, c.hi, 1);
    p.text(Box{12, 108, 216, 28}.facing(!white), "Promote pawn", c.ink, !white);
    for (int i = 0; i < 4; ++i) {
        const Box box = choice(i, white);
        p.rect(box, c.panelHi, 6);
        piece(p, box, white ? choices[i] : -choices[i]);
    }
}

void start() {
    if (!game) game = new (std::nothrow) chess::Game;
    if (game) game->reset();
    selected = promoteTo = -1;
    scene.dirty();
}

void undo() {
    const auto before = view();
    const bool ended = game->result != chess::Result::Playing;
    if (promoteTo >= 0) {
        promoteTo = -1;
        scene.dirty(promotion);
        return;
    }
    if (!game->undo()) return;
    selected = -1;
    if (ended) scene.dirty();
    else {
        dirtyChanges(before);
        scene.statusDirty(true);
    }
}

void play(int to, int promo = 0) {
    const auto before = view();
    if (!game->play({uint8_t(selected), uint8_t(to), uint8_t(promo)})) return;
    if (promoteTo >= 0) scene.dirty(promotion);
    selected = promoteTo = -1;
    if (game->result != chess::Result::Playing) scene.dirty();
    else {
        dirtyChanges(before);
        scene.statusDirty(true);
    }
}

void tap(int x, int y) {
    if (!game || game->result != chess::Result::Playing) {
        if (Scene::either(Scene::newButton, x, y)) start();
        else if (game && Scene::either(Scene::undoButton, x, y)) undo();
        return;
    }
    if (Scene::either({186, kHeight - 30, 49, 30}, x, y)) {
        start();
        return;
    }
    if (Scene::either({5, kHeight - 30, 49, 30}, x, y)) {
        undo();
        return;
    }
    if (promoteTo >= 0) {
        for (int i = 0; i < 4; ++i)
            if (choice(i, game->now.white).hit(x, y)) {
                play(promoteTo, choices[i]);
                return;
            }
        return;
    }
    if (!board.hit(x, y)) return;
    const int square = chess::at((x - board.x) / 28, 7 - (y - board.y) / 28);
    if (selected >= 0 && game->canMove(selected, square)) {
        if (game->needsPromotion(selected, square)) {
            promoteTo = square;
            scene.dirty(promotion);
        } else play(square);
        return;
    }
    const auto before = view();
    selected = selected != square && game->canMove(square, -1) ? square : -1;
    dirtyChanges(before);
}

void open(lv_obj_t *parent) {
    selected = promoteTo = -1;
    scene.open(parent, draw, tap);
}

void close() {
    scene.close();
    delete game;
    game = nullptr;
}

}

extern const App kChessApp{"chess", "Chess", "2 players", open, close};

}

