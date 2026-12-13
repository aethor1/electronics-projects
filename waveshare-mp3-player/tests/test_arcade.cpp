#include "games/FlapCore.h"
#include "games/MergeCore.h"
#include "games/SnakeCore.h"
#include "games/Swipe.h"
#include <stdio.h>
#include <stdlib.h>

namespace {

int failures = 0;

void expect(bool cond, const char *msg, int line) {
    if (!cond) {
        fprintf(stderr, "FAIL line %d: %s\n", line, msg);
        ++failures;
    }
}

#define CHECK(c) expect((c), #c, __LINE__)

void testFlap() {
    games::FlapCore f;
    f.reset(42);
    CHECK(f.state == games::FlapCore::State::Ready);
    CHECK(f.score == 0);
    CHECK(f.notePxY() == games::FlapCore::kSkyH / 2);
    CHECK(f.gates[0].x > games::FlapCore::kFieldW * games::FlapCore::kScale);

    f.flap();
    CHECK(f.state == games::FlapCore::State::Playing);
    CHECK(f.velY == games::FlapCore::kFlapVel);

    int y0 = f.notePxY();
    f.step();
    CHECK(f.notePxY() < y0);

    for (int i = 0; i < 40; ++i) f.flap(), f.step();
    CHECK(f.state == games::FlapCore::State::Playing);
    CHECK(f.notePxY() >= games::FlapCore::kHitRy);

    f.reset(100);
    f.flap();
    f.gates[0].x = (games::FlapCore::kNoteX - games::FlapCore::kGateW / 2 + 2) * games::FlapCore::kScale;
    f.gates[0].gapY = int16_t(f.notePxY());
    f.gates[0].gapH = 80;
    f.gates[0].passed = false;
    int32_t s0 = f.currentSpeed();
    f.step();
    f.step();
    CHECK(f.state == games::FlapCore::State::Playing);
    CHECK(f.score == 1);
    f.score = 10;
    CHECK(f.currentSpeed() > s0);
    CHECK(f.currentGap() < games::FlapCore::kGapStart);
    f.score = 1000;
    CHECK(f.currentSpeed() == games::FlapCore::kSpeedMax);
    CHECK(f.currentGap() == games::FlapCore::kGapMin);

    f.reset(7);
    f.flap();
    f.gates[0].x = (games::FlapCore::kNoteX - 4) * games::FlapCore::kScale;
    f.gates[0].gapY = 40;
    f.gates[0].gapH = 60;
    f.noteY = 180 * games::FlapCore::kScale;
    f.step();
    CHECK(f.state == games::FlapCore::State::Over);

    f.reset(9);
    f.flap();
    for (int i = 0; i < 120 && f.state == games::FlapCore::State::Playing; ++i) f.step();
    CHECK(f.state == games::FlapCore::State::Over);

    CHECK(games::FlapCore::stepsForElapsed(0) == 0);
    CHECK(games::FlapCore::stepsForElapsed(32) == 0);
    CHECK(games::FlapCore::stepsForElapsed(33) == 1);
    CHECK(games::FlapCore::stepsForElapsed(65) == 1);
    CHECK(games::FlapCore::stepsForElapsed(66) == 2);
    CHECK(games::FlapCore::stepsForElapsed(300) == 2);
    printf("flap ok\n");
}

void testSnake() {
    games::SnakeCore s;
    s.reset(123);
    CHECK(s.state == games::SnakeCore::State::Ready);
    CHECK(s.length == 3);
    CHECK(s.food >= 0 && !s.occupies(s.food, s.length));

    CHECK(!s.queueDir(games::SnakeCore::Dir::Left));
    CHECK(s.state == games::SnakeCore::State::Ready);

    CHECK(s.queueDir(games::SnakeCore::Dir::Up));
    CHECK(s.state == games::SnakeCore::State::Playing);
    CHECK(s.queueDir(games::SnakeCore::Dir::Left));
    CHECK(s.pendingCount == 2);

    auto r1 = s.step();
    CHECK(r1.moved);
    CHECK(s.dir == games::SnakeCore::Dir::Up);
    auto r2 = s.step();
    CHECK(r2.moved);
    CHECK(s.dir == games::SnakeCore::Dir::Left);

    int16_t head = int16_t(s.body[0]);
    int hx = games::SnakeCore::colOf(head);
    int hy = games::SnakeCore::rowOf(head);
    s.food = games::SnakeCore::cellOf(hx - 1, hy);
    uint32_t msBefore = s.stepMs();
    auto r3 = s.step();
    CHECK(r3.moved && r3.ate);
    CHECK(s.score == 1);
    CHECK(s.length == 4);
    CHECK(s.stepMs() < msBefore);
    CHECK(s.food >= 0 && !s.occupies(s.food, s.length));

    s.reset(55);
    s.start();
    s.length = 4;
    s.body[0] = uint8_t(games::SnakeCore::cellOf(5, 5));
    s.body[1] = uint8_t(games::SnakeCore::cellOf(6, 5));
    s.body[2] = uint8_t(games::SnakeCore::cellOf(6, 6));
    s.body[3] = uint8_t(games::SnakeCore::cellOf(5, 6));
    s.dir = games::SnakeCore::Dir::Down;
    s.food = games::SnakeCore::cellOf(0, 0);
    auto rTail = s.step();
    CHECK(rTail.moved && s.state == games::SnakeCore::State::Playing);

    for (int i = 0; i < 30 && s.state == games::SnakeCore::State::Playing; ++i) s.step();
    CHECK(s.state == games::SnakeCore::State::Over);

    s.reset(77);
    s.start();
    s.length = games::SnakeCore::kMaxCells - 1;
    int idx = 0;
    for (int r = 0; r < games::SnakeCore::kRows; ++r) {
        for (int c = 0; c < games::SnakeCore::kCols; ++c) {
            if (r == 0 && c == 0) continue;
            s.body[idx++] = uint8_t(games::SnakeCore::cellOf(c, r));
        }
    }
    s.body[0] = uint8_t(games::SnakeCore::cellOf(1, 0));
    s.dir = games::SnakeCore::Dir::Left;
    s.food = games::SnakeCore::cellOf(0, 0);
    auto rWin = s.step();
    CHECK(rWin.ate && s.state == games::SnakeCore::State::Won);

    s.reset(88);
    s.start();
    CHECK(s.queueDir(games::SnakeCore::Dir::Up));
    CHECK(s.queueDir(games::SnakeCore::Dir::Left));
    CHECK(!s.queueDir(games::SnakeCore::Dir::Down));
    CHECK(s.pendingCount == 2);
    s.step();
    CHECK(s.dir == games::SnakeCore::Dir::Up);
    s.step();
    CHECK(s.dir == games::SnakeCore::Dir::Left);
    CHECK(s.state == games::SnakeCore::State::Playing);

    s.reset(99);
    s.start();
    s.food = games::SnakeCore::cellOf(0, 0);
    games::Swipe cont{true};
    int cx = 120;
    int cy = 120;
    cont.press(cx, cy);
    const int dxs[8] = {0, -16, 0, 16, 0, -16, 0, 16};
    const int dys[8] = {-16, 0, 16, 0, -16, 0, 16, 0};
    const games::SnakeCore::Dir expected[8] = {
        games::SnakeCore::Dir::Up,
        games::SnakeCore::Dir::Left,
        games::SnakeCore::Dir::Down,
        games::SnakeCore::Dir::Right,
        games::SnakeCore::Dir::Up,
        games::SnakeCore::Dir::Left,
        games::SnakeCore::Dir::Down,
        games::SnakeCore::Dir::Right
    };
    for (int i = 0; i < 8; ++i) {
        cx += dxs[i];
        cy += dys[i];
        auto sd = cont.move(cx, cy);
        CHECK(sd != games::Swipe::Dir::None);
        games::SnakeCore::Dir mapped =
            sd == games::Swipe::Dir::Up ? games::SnakeCore::Dir::Up :
            sd == games::Swipe::Dir::Down ? games::SnakeCore::Dir::Down :
            sd == games::Swipe::Dir::Left ? games::SnakeCore::Dir::Left :
            games::SnakeCore::Dir::Right;
        CHECK(mapped == expected[i]);
        CHECK(s.queueDir(mapped));
        auto r = s.step();
        CHECK(r.moved);
        CHECK(s.dir == expected[i]);
        CHECK(s.state == games::SnakeCore::State::Playing);
    }
    cont.release(cx, cy);

    s.reset(101);
    s.start();
    s.food = games::SnakeCore::cellOf(0, 0);
    for (int i = 0; i < 8; ++i) {
        cont.press(120, 120);
        auto sd = cont.move(120 + dxs[i], 120 + dys[i]);
        CHECK(sd != games::Swipe::Dir::None);
        CHECK(cont.release(120 + dxs[i], 120 + dys[i]) == games::Swipe::Dir::None);
        games::SnakeCore::Dir mapped =
            sd == games::Swipe::Dir::Up ? games::SnakeCore::Dir::Up :
            sd == games::Swipe::Dir::Down ? games::SnakeCore::Dir::Down :
            sd == games::Swipe::Dir::Left ? games::SnakeCore::Dir::Left :
            games::SnakeCore::Dir::Right;
        CHECK(s.queueDir(mapped));
        auto r = s.step();
        CHECK(r.moved);
        CHECK(s.dir == expected[i]);
    }
    printf("snake ok\n");
}

void testMerge() {
    games::MergeCore m;
    m.reset(321);
    CHECK(m.state == games::MergeCore::State::Ready);
    int nonZero = 0;
    for (int i = 0; i < 16; ++i) {
        if (m.cells[i] != 0) {
            CHECK(m.cells[i] == 2 || m.cells[i] == 4);
            ++nonZero;
        }
    }
    CHECK(nonZero == 2);

    m.start();
    for (int i = 0; i < 16; ++i) m.cells[i] = 0;
    m.cells[0] = 2; m.cells[1] = 2; m.cells[2] = 2; m.cells[3] = 2;
    m.cells[4] = 4; m.cells[5] = 2; m.cells[6] = 2; m.cells[7] = 0;
    m.score = 0;
    CHECK(m.swipe(games::MergeCore::Dir::Left));
    CHECK(m.cells[0] == 4 && m.cells[1] == 4);
    CHECK(m.cells[4] == 4 && m.cells[5] == 4);
    CHECK(m.score == 12);
    CHECK(m.lastDirtyMask != 0);

    for (int i = 0; i < 16; ++i) m.cells[i] = 0;
    m.cells[0] = 2;
    CHECK(!m.swipe(games::MergeCore::Dir::Left));
    CHECK(!m.swipe(games::MergeCore::Dir::Up));
    CHECK(m.cells[0] == 2);

    CHECK(m.swipe(games::MergeCore::Dir::Right));
    CHECK(m.cells[3] == 2);
    CHECK(m.swipe(games::MergeCore::Dir::Down));
    CHECK(m.cells[15] == 2);

    for (int i = 0; i < 16; ++i) m.cells[i] = 0;
    m.cells[0] = 1024;
    m.cells[1] = 1024;
    m.reached2048 = false;
    CHECK(m.swipe(games::MergeCore::Dir::Left));
    CHECK(m.state == games::MergeCore::State::Won);
    m.keepPlaying();
    CHECK(m.state == games::MergeCore::State::Playing);

    uint16_t locked[16] = {
        2, 4, 8, 16,
        32, 64, 128, 256,
        2, 4, 8, 16,
        32, 64, 128, 0
    };
    for (int i = 0; i < 16; ++i) m.cells[i] = locked[i];
    m.cells[14] = 128;
    m.cells[15] = 0;
    m.cells[12] = 32;
    m.cells[13] = 64;
    m.cells[15] = 2;
    m.cells[11] = 16;
    CHECK(!m.canMove());

    for (int i = 0; i < 16; ++i) m.cells[i] = locked[i];
    m.cells[14] = 0;
    m.cells[15] = 128;
    m.rng = 1;
    CHECK(m.swipe(games::MergeCore::Dir::Left));
    CHECK(m.state == games::MergeCore::State::Over || m.canMove());
    printf("merge ok\n");
}

void testSwipe() {
    using Dir = games::Swipe::Dir;
    games::Swipe sw{false};

    sw.press(100, 100);
    CHECK(sw.move(111, 100) == Dir::None);
    CHECK(sw.move(112, 100) == Dir::Right);
    CHECK(sw.move(140, 100) == Dir::None);
    CHECK(sw.release(150, 100) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(88, 101) == Dir::Left);
    CHECK(sw.release(80, 101) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(101, 88) == Dir::Up);
    CHECK(sw.release(101, 80) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(99, 112) == Dir::Down);
    CHECK(sw.release(99, 120) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(112, 111) == Dir::None);
    CHECK(sw.move(118, 117) == Dir::None);
    CHECK(sw.move(123, 122) == Dir::None);
    CHECK(sw.move(124, 121) == Dir::Right);
    CHECK(sw.release(124, 121) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(112, 112) == Dir::None);
    CHECK(sw.move(113, 120) == Dir::Down);

    sw.press(100, 100);
    CHECK(sw.move(114, 113) == Dir::None);
    CHECK(sw.release(115, 112) == Dir::Right);

    sw.press(100, 100);
    CHECK(sw.move(105, 95) == Dir::None);
    CHECK(sw.move(110, 91) == Dir::None);
    CHECK(sw.move(116, 94) == Dir::Right);

    sw.press(100, 100);
    CHECK(sw.move(95, 106) == Dir::None);
    CHECK(sw.move(90, 109) == Dir::None);
    CHECK(sw.move(85, 106) == Dir::Left);

    sw.press(100, 100);
    CHECK(sw.move(104, 97) == Dir::None);
    CHECK(sw.move(97, 103) == Dir::None);
    CHECK(sw.move(102, 99) == Dir::None);
    CHECK(sw.release(103, 98) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(104, 104) == Dir::None);
    CHECK(sw.move(96, 108) == Dir::None);
    CHECK(sw.move(103, 113) == Dir::Down);

    sw.press(100, 100);
    CHECK(sw.release(106, 100) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.release(107, 100) == Dir::Right);
    sw.press(100, 100);
    CHECK(sw.release(93, 101) == Dir::Left);
    sw.press(100, 100);
    CHECK(sw.release(100, 93) == Dir::Up);
    sw.press(100, 100);
    CHECK(sw.release(101, 107) == Dir::Down);

    sw.press(100, 100);
    CHECK(sw.move(140, 106) == Dir::Right);
    CHECK(sw.release(140, 106) == Dir::None);

    sw.press(100, 100);
    CHECK(sw.move(100, 62) == Dir::Up);
    CHECK(sw.release(102, 58) == Dir::None);

    sw.press(100, 100);
    sw.cancel();
    CHECK(sw.move(150, 100) == Dir::None);
    CHECK(sw.release(150, 100) == Dir::None);

    games::Swipe cont{true};
    cont.press(100, 100);
    CHECK(cont.move(114, 102) == Dir::Right);
    CHECK(cont.move(116, 116) == Dir::Down);
    CHECK(cont.move(102, 118) == Dir::Left);
    CHECK(cont.move(100, 104) == Dir::Up);
    CHECK(cont.release(100, 104) == Dir::None);
    printf("swipe ok\n");
}

}

int main() {
    testFlap();
    testSnake();
    testMerge();
    testSwipe();
    if (failures) {
        fprintf(stderr, "%d test failure(s)\n", failures);
        return 1;
    }
    printf("all arcade core tests passed\n");
    return 0;
}
