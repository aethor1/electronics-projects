#pragma once
#include <cstdint>

namespace games::tictac {

struct Game {
    uint8_t cells[9]{};
    int turn = 1, winner = 0, moves = 0;

    bool finished() const { return winner || moves == 9; }

    bool play(int i) {
        if (i < 0 || i >= 9 || cells[i] || finished()) return false;
        cells[i] = uint8_t(turn);
        ++moves;
        constexpr int lines[][3] = {{0,1,2}, {3,4,5}, {6,7,8}, {0,3,6}, {1,4,7}, {2,5,8}, {0,4,8}, {2,4,6}};
        for (const auto &line : lines)
            if (cells[line[0]] == turn && cells[line[1]] == turn && cells[line[2]] == turn) winner = turn;
        if (!winner) turn = 3 - turn;
        return true;
    }
};

}

