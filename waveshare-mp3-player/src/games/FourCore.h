#pragma once
#include <cstdint>

namespace games::four {

constexpr int kCols = 7, kRows = 6;

struct Game {
    uint8_t cells[kRows][kCols]{};
    int turn = 1, winner = 0, moves = 0;

    bool finished() const { return winner || moves == kRows * kCols; }

    int drop(int col) {
        if (col < 0 || col >= kCols || finished()) return -1;
        int row = kRows - 1;
        while (row >= 0 && cells[row][col]) --row;
        if (row < 0) return -1;
        cells[row][col] = uint8_t(turn);
        ++moves;
        constexpr int directions[][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
        for (const auto &d : directions) {
            int total = 1;
            for (int sign = -1; sign <= 1; sign += 2) {
                int x = col + d[0] * sign, y = row + d[1] * sign;
                for (; x >= 0 && x < kCols && y >= 0 && y < kRows && cells[y][x] == turn;
                     x += d[0] * sign, y += d[1] * sign) ++total;
            }
            if (total >= 4) winner = turn;
        }
        if (!winner) turn = 3 - turn;
        return row;
    }
};

}

