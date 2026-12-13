#include <stdio.h>
#include <stdlib.h>
#include <memory>
#include "games/ChessCore.h"
#include "games/DotsCore.h"
#include "games/FourCore.h"
#include "games/PongCore.h"
#include "games/TicTacCore.h"

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

namespace chess = games::chess;

static uint64_t perft(const chess::Position &p, int depth) {
    auto list = std::make_unique<chess::MoveList>();
    chess::legalMoves(p, *list);
    if (depth == 1) return uint64_t(list->count);
    uint64_t total = 0;
    for (int i = 0; i < list->count; ++i) {
        chess::Position next = p;
        chess::apply(next, list->items[i]);
        total += perft(next, depth - 1);
    }
    return total;
}
static uint64_t perftFen(const char *fen, int depth) {
    chess::Position p;
    CHECK(chess::parseFen(fen, p));
    return perft(p, depth);
}
static chess::Move uci(const char *text) {
    chess::Move m;
    m.from = uint8_t(chess::at(text[0] - 'a', text[1] - '1'));
    m.to = uint8_t(chess::at(text[2] - 'a', text[3] - '1'));
    if (text[4]) m.promo = text[4] == 'q' ? chess::kQueen : text[4] == 'r' ? chess::kRook : text[4] == 'b' ? chess::kBishop : chess::kKnight;
    return m;
}
static void fenGame(chess::Game &g, const char *fen) {
    chess::Position p;
    CHECK(chess::parseFen(fen, p));
    g.reset(p);
}
static void testChess() {
    CHECK(perft(chess::startPosition(), 1) == 20);
    CHECK(perft(chess::startPosition(), 2) == 400);
    CHECK(perft(chess::startPosition(), 3) == 8902);
    const auto startPerft = perft(chess::startPosition(), 4);
    CHECK(startPerft == 197281);
    const char *kiwipete = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -";
    CHECK(perftFen(kiwipete, 1) == 48);
    CHECK(perftFen(kiwipete, 2) == 2039);
    const auto kiwipetePerft = perftFen(kiwipete, 3);
    CHECK(kiwipetePerft == 97862);
    printf("Chess perft: start d4 = %llu, Kiwipete d3 = %llu\n",
           static_cast<unsigned long long>(startPerft), static_cast<unsigned long long>(kiwipetePerft));
    CHECK(perftFen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - -", 4) == 43238);
    CHECK(perftFen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq -", 3) == 9467);
    CHECK(perftFen("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ -", 3) == 62379);

    auto g = std::make_unique<chess::Game>();
    g->reset();
    for (const char *m : {"f2f3", "e7e5", "g2g4", "d8h4"}) CHECK(g->play(uci(m)));
    CHECK(g->result == chess::Result::BlackMates && g->check() && !g->play(uci("a2a3")));
    CHECK(g->undo() && g->result == chess::Result::Playing && g->past.size() == 3);
    while (g->undo()) {}
    const chess::Position start = chess::startPosition();
    CHECK(!memcmp(g->now.board, start.board, 64) && g->now.castle == 15);
    CHECK(!g->play(uci("e2e5")) && !g->play(uci("e7e5")));

    for (int i = 0; i < 2; ++i)
        for (const char *m : {"g1f3", "g8f6", "f3g1", "f6g8"}) {
            CHECK(g->result == chess::Result::Playing);
            CHECK(g->play(uci(m)));
        }
    CHECK(g->result == chess::Result::Repetition);

    fenGame(*g, "7k/5Q2/6K1/8/8/8/8/8 b - -");
    CHECK(g->result == chess::Result::Stalemate);
    fenGame(*g, "4k3/8/8/8/8/8/4P3/4K3 w - -");
    CHECK(g->result == chess::Result::Playing);
    fenGame(*g, "4k3/8/8/8/8/8/4p3/4K3 w - -");
    CHECK(g->play(uci("e1e2")) && g->result == chess::Result::Material);
    fenGame(*g, "4k1n1/8/8/8/8/8/8/4K1N1 w - -");
    CHECK(g->result == chess::Result::Playing);

    fenGame(*g, "4k3/8/8/8/8/8/8/R3K2R w KQ -");
    CHECK(g->canMove(4, 6) && g->canMove(4, 2));
    CHECK(g->play(uci("e1g1")) && g->now.board[5] == chess::kRook && !g->now.board[7] && !(g->now.castle & 3));
    fenGame(*g, "4k1r1/8/8/8/8/8/8/R3K2R w KQ -");
    CHECK(!g->canMove(4, 6) && g->canMove(4, 2));

    fenGame(*g, "4k3/3p4/8/4P3/8/8/8/4K3 b - -");
    CHECK(g->play(uci("d7d5")) && g->now.ep == 43 && g->play(uci("e5d6")) && !g->now.board[35]);

    fenGame(*g, "8/P6k/8/8/8/8/8/K7 w - -");
    CHECK(g->needsPromotion(48, 56) && g->play(uci("a7a8n")) && g->now.board[56] == chess::kKnight);

    fenGame(*g, "7k/8/8/8/8/8/8/KR6 w - - 98 51");

    CHECK(g->play(uci("b1b2")) && g->result == chess::Result::Playing);
    CHECK(g->play(uci("h8g8")) && g->result == chess::Result::FiftyMoves);

    fenGame(*g, "k3r3/3p4/8/4P3/8/8/8/4K3 b - -");
    CHECK(g->play(uci("d7d5")) && g->now.ep == -1 && !g->play(uci("e5d6")));
    CHECK(g->undo() && g->now.board[51] == -chess::kPawn);
    fenGame(*g, "4k3/8/8/8/8/8/8/R3K3 w KQ -");
    CHECK(!g->canMove(4, 6) && g->canMove(4, 2));
    CHECK(g->play(uci("e1c1")) && g->undo() && g->now.board[0] == chess::kRook && g->now.castle == 3);
    fenGame(*g, "4k3/3p4/8/4P3/8/8/8/4K3 b - -");
    CHECK(g->play(uci("d7d5")) && g->play(uci("e5d6")));
    CHECK(g->undo() && g->now.ep == 43 && g->now.board[35] == -chess::kPawn);
    fenGame(*g, "1r6/P6k/8/8/8/8/8/K7 w - -");
    CHECK(g->play(uci("a7b8r")) && g->undo() && g->now.board[48] == chess::kPawn && g->now.board[57] == -chess::kRook);

    srand(1);
    g->reset();
    for (int i = 0; i < 3000; ++i) {
        if (g->result != chess::Result::Playing) g->reset();
        const auto before = g->now;
        const auto move = g->legal.items[rand() % g->legal.count];
        CHECK(g->play(move));
        CHECK(g->undo() && g->now.samePlacement(before) && g->now.halfmoves == before.halfmoves &&
              g->now.king[0] == before.king[0] && g->now.king[1] == before.king[1]);
        CHECK(g->play(move));
    }
    puts("chess ok");
}

static void testDots() {
    using namespace games::dots;
    Game game;
    CHECK(!game.play(-1) && !game.play(kEdges));
    for (const int edge : {horizontal(0, 0), horizontal(1, 0), horizontal(0, 1), horizontal(1, 1),
                           vertical(0, 0), vertical(2, 0)}) CHECK(game.play(edge));
    CHECK(game.turn == 1 && game.score[0] == 0);
    CHECK(!game.play(vertical(0, 0)) && game.turn == 1);
    CHECK(game.play(vertical(1, 0)) && game.turn == 1 && game.score[0] == 2);
    CHECK(game.boxes[0] == 1 && game.boxes[1] == 1);
    for (int i = 0; i < kEdges; ++i)
        if (!game.edges[i]) CHECK(game.play(i));
    CHECK(game.finished() && game.score[0] + game.score[1] == 25 && game.winner() != 0);
    CHECK(!game.play(horizontal(4, 5)));
    puts("dots ok");
}

static void testFour() {
    using games::four::Game;
    for (bool mirror : {false, true}) {
        Game game;
        CHECK(game.drop(-1) == -1 && game.drop(7) == -1);
        for (int c : {0, 1, 1, 2, 6, 2, 2, 3, 6, 3, 5, 3, 3})
            CHECK(game.drop(mirror ? 6 - c : c) >= 0);
        CHECK(game.finished() && game.winner == 1 && game.drop(4) == -1);
    }
    Game game;
    for (int c : {0, 6, 1, 6, 2, 5, 3}) CHECK(game.drop(c) >= 0);
    CHECK(game.winner == 1);
    game = {};
    for (int row = 5; row >= 0; --row) CHECK(game.drop(0) == row);
    CHECK(game.drop(0) == -1 && game.turn == 1);
    for (int c : {1, 2, 1, 2, 1, 2, 1}) CHECK(game.drop(c) >= 0);
    CHECK(game.winner == 1 && game.finished());
    game = {};
    for (int c : {1,3,4,0,1,5,4,2,0,1,5,1,0,2,3,3,6,5,5,3,3,3,0,5,5,4,1,1,4,0,0,4,4,6,6,6,6,6,2,2,2,2})
        CHECK(game.drop(c) >= 0);
    CHECK(game.finished() && !game.winner);
    puts("four ok");
}

static void testTicTac() {
    games::tictac::Game game;
    CHECK(!game.play(-1) && !game.play(9));
    CHECK(game.play(0) && !game.play(0) && game.turn == 2);
    for (int i : {4, 1, 5, 2}) CHECK(game.play(i));
    CHECK(game.winner == 1 && !game.play(8));
    game = {};
    for (int i : {0, 1, 2, 4, 5, 3, 7, 8, 6}) CHECK(game.play(i));
    CHECK(game.finished() && !game.winner);
    puts("tictac ok");
}

static void testPong() {
    using games::pong::Game;
    Game game;
    game.movePaddle(0, -200);
    game.movePaddle(1, 900);
    CHECK(game.paddle[0] == Game::kLeft + Game::kPaddleHalf);
    CHECK(game.paddle[1] == Game::kRight - Game::kPaddleHalf);
    game.wait = 0;
    game.x = Game::kRight - Game::kBallRadius;
    game.step();
    CHECK(game.dx < 0 && game.x < Game::kRight - Game::kBallRadius);
    for (int side : {0, 1}) {
        game = {};
        game.wait = 0;
        game.dy = side ? -3 : 3;
        game.y = side ? Game::kTopPaddle + Game::kPaddleHeight + Game::kBallRadius + 1 :
                        Game::kBottomPaddle - Game::kBallRadius - 2;
        game.step();
        CHECK((game.dy > 0) == (side == 1) && game.score[0] + game.score[1] == 0);
    }

    for (int side : {0, 1}) {
        game = {};
        for (int point = 1; point <= Game::kGoal; ++point) {
            game.wait = 0;
            game.y = side ? Game::kBottom - Game::kBallRadius : Game::kTop + Game::kBallRadius;
            game.dy = side ? 3 : -3;
            game.step();
            CHECK(game.score[side] == point && game.winner == (point == Game::kGoal ? side + 1 : 0));
        }
        game.step();
        CHECK(game.score[side] == Game::kGoal);
    }
    puts("pong ok");
}

int main() {
    testChess();
    testDots();
    testFour();
    testTicTac();
    testPong();
    printf("%d checks passed\n", checks);
}
