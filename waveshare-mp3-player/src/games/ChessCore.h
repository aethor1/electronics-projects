#pragma once
#include <stdint.h>
#include <string.h>
#include <initializer_list>
#include <deque>

namespace games::chess {

enum Piece : int8_t { kNone, kPawn, kKnight, kBishop, kRook, kQueen, kKing };
enum class Result : uint8_t { Playing, WhiteMates, BlackMates, Stalemate, FiftyMoves, Repetition, Material };

struct Move {
    uint8_t from = 0, to = 0, promo = 0;
    bool operator==(const Move &o) const { return from == o.from && to == o.to && promo == o.promo; }
};
struct MoveList {
    Move items[324];
    int count = 0;
    void add(int from, int to, int promo = 0) { items[count++] = {uint8_t(from), uint8_t(to), uint8_t(promo)}; }
};

constexpr int fileOf(int sq) { return sq & 7; }
constexpr int rankOf(int sq) { return sq >> 3; }
constexpr int at(int file, int rank) { return rank * 8 + file; }
constexpr int kindOf(int piece) { return piece < 0 ? -piece : piece; }

struct Position {
    int8_t board[64];
    bool white;
    uint8_t castle;
    int8_t ep;
    uint8_t halfmoves;
    int8_t king[2];
    bool samePlacement(const Position &o) const {
        return white == o.white && castle == o.castle && ep == o.ep && !memcmp(board, o.board, 64);
    }
};

constexpr int8_t kKnightSteps[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
constexpr int8_t kRays[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

inline bool parseFen(const char *fen, Position &p) {
    p = {};
    p.ep = -1;
    p.king[0] = p.king[1] = -1;
    int file = 0, rank = 7;
    for (; *fen && *fen != ' '; ++fen) {
        if (*fen == '/') {
            if (file != 8 || rank == 0) return false;
            file = 0;
            --rank;
            continue;
        }
        if (*fen >= '1' && *fen <= '8') {
            file += *fen - '0';
            if (file > 8) return false;
            continue;
        }
        const char lower = char(*fen | 32);
        const char *names = "pnbrqk", *hit = strchr(names, lower);
        if (!hit || file >= 8) return false;
        const int kind = int(hit - names) + 1;
        const bool white = *fen != lower;
        p.board[at(file, rank)] = int8_t(white ? kind : -kind);
        if (kind == kKing) {
            int8_t &king = p.king[white ? 0 : 1];
            if (king >= 0) return false;
            king = int8_t(at(file, rank));
        }
        ++file;
    }
    if (file != 8 || rank || p.king[0] < 0 || p.king[1] < 0 || *fen++ != ' ') return false;
    if (*fen != 'w' && *fen != 'b') return false;
    p.white = *fen++ == 'w';
    if (*fen++ != ' ') return false;
    if (*fen == '-') ++fen;
    else {
        for (; *fen && *fen != ' '; ++fen) {
            const char *rights = "KQkq", *hit = strchr(rights, *fen);
            if (!hit) return false;
            p.castle |= 1 << (hit - rights);
        }
    }
    if (*fen++ != ' ') return false;
    if (*fen == '-') ++fen;
    else {
        const char targetRank = p.white ? '6' : '3';
        if (*fen < 'a' || *fen > 'h' || fen[1] != targetRank) return false;
        p.ep = int8_t(at(fen[0] - 'a', targetRank - '1'));
        const int side = p.white ? 1 : -1;
        if (p.board[p.ep] || p.board[p.ep - 8 * side] != -side * kPawn) return false;
        fen += 2;
    }
    if (*fen == ' ') {
        ++fen;
        if (*fen < '0' || *fen > '9') return false;
        int clock = 0;
        for (; *fen >= '0' && *fen <= '9'; ++fen)
            if (clock < 255) clock = clock * 10 + *fen - '0';
        p.halfmoves = uint8_t(clock > 255 ? 255 : clock);
        return *fen == 0 || *fen == ' ';
    }
    return *fen == 0;
}
inline Position startPosition() {
    Position p;
    parseFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq -", p);
    return p;
}

inline bool attacked(const Position &p, int sq, bool byWhite) {
    const int side = byWhite ? 1 : -1, f = fileOf(sq), r = rankOf(sq);
    const int pawnRank = r - side;
    if (pawnRank >= 0 && pawnRank < 8) {
        if (f > 0 && p.board[at(f - 1, pawnRank)] == side * kPawn) return true;
        if (f < 7 && p.board[at(f + 1, pawnRank)] == side * kPawn) return true;
    }
    for (const auto &s : kKnightSteps) {
        const int x = f + s[0], y = r + s[1];
        if (x >= 0 && x < 8 && y >= 0 && y < 8 && p.board[at(x, y)] == side * kKnight) return true;
    }
    for (int d = 0; d < 8; ++d) {
        int x = f + kRays[d][0], y = r + kRays[d][1];
        for (int n = 1; x >= 0 && x < 8 && y >= 0 && y < 8; ++n, x += kRays[d][0], y += kRays[d][1]) {
            const int piece = p.board[at(x, y)] * side;
            if (!piece) continue;
            if (piece == kQueen || piece == (d < 4 ? kRook : kBishop) || (n == 1 && piece == kKing)) return true;
            break;
        }
    }
    return false;
}
inline bool inCheck(const Position &p) { return attacked(p, p.king[p.white ? 0 : 1], !p.white); }

inline void addPawn(MoveList &out, int from, int to) {
    if (rankOf(to) == 0 || rankOf(to) == 7)
        for (int promo : {kQueen, kRook, kBishop, kKnight}) out.add(from, to, promo);
    else out.add(from, to);
}
inline void pseudoMoves(const Position &p, MoveList &out, bool capturesOnly = false) {
    out.count = 0;
    const int side = p.white ? 1 : -1;
    for (int from = 0; from < 64; ++from) {
        const int kind = p.board[from] * side;
        if (kind <= 0) continue;
        const int f = fileOf(from), r = rankOf(from);
        if (kind == kPawn) {
            const int step = r + side;
            if (step < 0 || step > 7) continue;
            if (!p.board[at(f, step)] && (!capturesOnly || step == 0 || step == 7)) {
                addPawn(out, from, at(f, step));
                if (!capturesOnly && r == (p.white ? 1 : 6) && !p.board[at(f, r + 2 * side)]) out.add(from, at(f, r + 2 * side));
            }
            for (int dx : {-1, 1}) {
                const int x = f + dx;
                if (x < 0 || x > 7) continue;
                const int to = at(x, step);
                if (p.board[to] * side < 0 || to == p.ep) addPawn(out, from, to);
            }
        } else if (kind == kKnight) {
            for (const auto &s : kKnightSteps) {
                const int x = f + s[0], y = r + s[1];
                if (x < 0 || x > 7 || y < 0 || y > 7) continue;
                const int target = p.board[at(x, y)] * side;
                if (target < 0 || (!target && !capturesOnly)) out.add(from, at(x, y));
            }
        } else {
            for (int d = kind == kBishop ? 4 : 0; d < (kind == kRook ? 4 : 8); ++d) {
                int x = f + kRays[d][0], y = r + kRays[d][1];
                for (; x >= 0 && x < 8 && y >= 0 && y < 8; x += kRays[d][0], y += kRays[d][1]) {
                    const int target = p.board[at(x, y)] * side;
                    if (target < 0 || (!target && !capturesOnly)) out.add(from, at(x, y));
                    if (target || kind == kKing) break;
                }
            }
            if (kind == kKing && !capturesOnly) {
                const int home = p.white ? 4 : 60, rights = p.white ? p.castle : p.castle >> 2;
                if (from != home || !(rights & 3) || attacked(p, home, !p.white)) continue;
                if ((rights & 1) && p.board[home + 3] == side * kRook && !p.board[home + 1] && !p.board[home + 2] && !attacked(p, home + 1, !p.white))
                    out.add(home, home + 2);
                if ((rights & 2) && p.board[home - 4] == side * kRook && !p.board[home - 1] && !p.board[home - 2] && !p.board[home - 3] &&
                    !attacked(p, home - 1, !p.white))
                    out.add(home, home - 2);
            }
        }
    }
}

inline uint8_t rightsLost(int sq) {
    switch (sq) {
        case 0: return 2;
        case 4: return 3;
        case 7: return 1;
        case 56: return 8;
        case 60: return 12;
        case 63: return 4;
        default: return 0;
    }
}
inline void apply(Position &p, Move m) {
    const int side = p.white ? 1 : -1, piece = p.board[m.from], kind = kindOf(piece);
    const bool capture = p.board[m.to] != 0;
    p.board[m.from] = 0;
    p.board[m.to] = int8_t(m.promo ? side * m.promo : piece);
    if (kind == kPawn && m.to == p.ep) p.board[m.to - 8 * side] = 0;
    p.ep = -1;
    if (kind == kPawn && (m.to - m.from == 16 || m.from - m.to == 16)) {
        const int f = fileOf(m.to);
        if ((f > 0 && p.board[m.to - 1] == -side * kPawn) || (f < 7 && p.board[m.to + 1] == -side * kPawn))
            p.ep = int8_t((m.from + m.to) / 2);
    }
    if (kind == kKing) {
        p.king[p.white ? 0 : 1] = int8_t(m.to);
        if (m.to - m.from == 2) { p.board[m.to - 1] = p.board[m.to + 1]; p.board[m.to + 1] = 0; }
        if (m.from - m.to == 2) { p.board[m.to + 1] = p.board[m.to - 2]; p.board[m.to - 2] = 0; }
    }
    p.castle &= uint8_t(~(rightsLost(m.from) | rightsLost(m.to)));
    p.halfmoves = kind == kPawn || capture ? 0 : uint8_t(p.halfmoves < 255 ? p.halfmoves + 1 : 255);
    p.white = !p.white;
}
inline bool isLegal(const Position &p, Move m) {
    Position next = p;
    apply(next, m);
    return !attacked(next, next.king[p.white ? 0 : 1], next.white);
}
inline void legalMoves(const Position &p, MoveList &out) {
    pseudoMoves(p, out);
    int kept = 0;
    for (int i = 0; i < out.count; ++i)
        if (isLegal(p, out.items[i])) out.items[kept++] = out.items[i];
    out.count = kept;
}
inline bool deadMaterial(const Position &p) {
    int minors = 0, bishops[2] = {0, 0};
    for (int sq = 0; sq < 64; ++sq) {
        const int kind = kindOf(p.board[sq]);
        if (kind == kPawn || kind == kRook || kind == kQueen) return false;
        if (kind == kKnight || kind == kBishop) ++minors;
        if (kind == kBishop) ++bishops[(fileOf(sq) + rankOf(sq)) & 1];
    }
    return minors <= 1 || minors == bishops[0] || minors == bishops[1];
}

struct Game {
    struct Entry {
        Move move;
        int8_t captured, ep;
        uint8_t castle, halfmoves;
    };
    Position now;
    std::deque<Entry> past;
    MoveList legal;
    Result result;

    void reset(const Position &p) {
        now = p;
        past.clear();
        refresh();
    }
    void reset() { reset(startPosition()); }
    bool play(Move m) {
        if (result != Result::Playing) return false;
        bool known = false;
        for (int i = 0; i < legal.count; ++i) known |= legal.items[i] == m;
        if (!known) return false;
        past.push_back({m, now.board[m.to], now.ep, now.castle, now.halfmoves});
        apply(now, m);
        refresh();
        return true;
    }
    bool undo() {
        if (past.empty()) return false;
        restore(now, past.back());
        past.pop_back();
        refresh();
        return true;
    }
    bool check() const { return inCheck(now); }
    bool canMove(int from, int to) const {
        for (int i = 0; i < legal.count; ++i)
            if (legal.items[i].from == from && (to < 0 || legal.items[i].to == to)) return true;
        return false;
    }
    bool needsPromotion(int from, int to) const {
        for (int i = 0; i < legal.count; ++i)
            if (legal.items[i].from == from && legal.items[i].to == to && legal.items[i].promo) return true;
        return false;
    }

private:
    static void restore(Position &p, const Entry &entry) {
        const Move m = entry.move;
        const int side = p.white ? -1 : 1;
        const int piece = m.promo ? side * kPawn : p.board[m.to];
        p.board[m.from] = int8_t(piece);
        p.board[m.to] = entry.captured;
        if (kindOf(piece) == kPawn && m.to == entry.ep) p.board[m.to - 8 * side] = int8_t(-side * kPawn);
        if (kindOf(piece) == kKing) {
            p.king[side > 0 ? 0 : 1] = int8_t(m.from);
            if (m.to - m.from == 2) {
                p.board[m.to + 1] = p.board[m.to - 1];
                p.board[m.to - 1] = 0;
            }
            if (m.from - m.to == 2) {
                p.board[m.to - 2] = p.board[m.to + 1];
                p.board[m.to + 1] = 0;
            }
        }
        p.white = !p.white;
        p.ep = entry.ep;
        p.castle = entry.castle;
        p.halfmoves = entry.halfmoves;
    }
    void refresh() {
        legalMoves(now, legal);
        if (now.ep >= 0) {
            bool usable = false;
            for (int i = 0; i < legal.count; ++i)
                usable |= legal.items[i].to == now.ep && kindOf(now.board[legal.items[i].from]) == kPawn;
            if (!usable) now.ep = -1;
        }
        result = judge();
    }
    Result judge() const {
        if (!legal.count) return !check() ? Result::Stalemate : now.white ? Result::BlackMates : Result::WhiteMates;
        if (deadMaterial(now)) return Result::Material;
        if (now.halfmoves >= 100) return Result::FiftyMoves;
        int seen = 1, left = now.halfmoves;
        Position earlier = now;
        for (auto it = past.rbegin(); it != past.rend() && left > 0; ++it, --left) {
            restore(earlier, *it);
            if (earlier.castle != now.castle) break;
            if (earlier.samePlacement(now) && ++seen == 3) return Result::Repetition;
        }
        return Result::Playing;
    }
};

}
