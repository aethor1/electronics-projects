#pragma once
#include <cstdint>

namespace games::dots {

constexpr int kSize = 5;
constexpr int kSideEdges = kSize * (kSize + 1);
constexpr int kEdges = kSideEdges * 2;
constexpr int horizontal(int x, int y) { return y * kSize + x; }
constexpr int vertical(int x, int y) { return kSideEdges + y * (kSize + 1) + x; }

struct Game {
    uint8_t edges[kEdges]{};
    uint8_t boxes[kSize * kSize]{};
    int score[2]{}, turn = 1, used = 0;

    bool finished() const { return used == kEdges; }
    int winner() const { return score[0] > score[1] ? 1 : score[1] > score[0] ? 2 : 0; }

    bool play(int edge) {
        if (edge < 0 || edge >= kEdges || edges[edge]) return false;
        edges[edge] = uint8_t(turn);
        ++used;
        int gained = 0;
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                auto &box = boxes[y * kSize + x];
                if (!box && edges[horizontal(x, y)] && edges[horizontal(x, y + 1)] &&
                    edges[vertical(x, y)] && edges[vertical(x + 1, y)]) {
                    box = uint8_t(turn);
                    ++gained;
                }
            }
        score[turn - 1] += gained;
        if (!gained) turn = 3 - turn;
        return true;
    }
};

}

