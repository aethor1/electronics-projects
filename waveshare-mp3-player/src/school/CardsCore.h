#pragma once
#include <algorithm>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>

namespace school::cards {

constexpr size_t kMaxCards = 500;
constexpr size_t kMaxDecks = 60;
constexpr size_t kMaxSideBytes = 400;
constexpr size_t kMaxDeckNameBytes = 40;
constexpr size_t kMaxDeckBytes = 65536;
constexpr size_t kMaxProgressBytes = 16384;
constexpr size_t kAgainSpacing = 3;
constexpr const char *kDecksDir = "/Player/cards";
constexpr const char *kProgressDir = "/Player/cards/progress";

inline bool isDeckFileName(const std::string &name) {
    if (name.size() <= 4 || name[0] == '.') return false;
    return name.compare(name.size() - 4, 4, ".txt") == 0;
}

inline std::string deckNameFromFile(const std::string &fileName) {
    return isDeckFileName(fileName) ? fileName.substr(0, fileName.size() - 4) : std::string();
}

inline std::string deckPath(const std::string &deckName) {
    return std::string(kDecksDir) + "/" + deckName + ".txt";
}

inline std::string progressPath(const std::string &deckName) {
    return std::string(kProgressDir) + "/" + deckName + ".txt";
}

inline uint8_t asciiLower(uint8_t c) {
    return (c >= 'A' && c <= 'Z') ? uint8_t(c + ('a' - 'A')) : c;
}

inline std::string cleanDeckName(const std::string &typed) {
    size_t a = 0;
    while (a < typed.size() && typed[a] == ' ') ++a;
    size_t b = typed.size();
    while (b > a && typed[b - 1] == ' ') --b;
    return typed.substr(a, b - a);
}

inline bool deckNameTaken(const std::vector<std::string> &files, const std::string &name) {
    const std::string target = name + ".txt";
    for (const auto &f : files) {
        if (f.size() != target.size()) continue;
        bool same = true;
        for (size_t i = 0; i < target.size(); ++i) {
            if (asciiLower(uint8_t(f[i])) != asciiLower(uint8_t(target[i]))) {
                same = false;
                break;
            }
        }
        if (same) return true;
    }
    return false;
}

inline bool isBlankSide(const std::string &text) {
    for (char c : text) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return false;
    }
    return true;
}

inline std::string escapeSide(const std::string &text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == '\\') {
            out += "\\\\";
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\t') {
            out.push_back(' ');
        } else if (c == '\r') {
            continue;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

inline bool appendCard(std::string &raw, const std::string &front, const std::string &back) {
    if (isBlankSide(front)) return false;
    const std::string ef = escapeSide(front);
    const std::string eb = escapeSide(back);
    const bool needLf = !raw.empty() && raw.back() != '\n';
    const size_t addLen = (needLf ? 1u : 0u) + ef.size() + 1u + eb.size() + 1u;
    if (addLen > kMaxDeckBytes || raw.size() > kMaxDeckBytes - addLen) return false;
    raw.reserve(raw.size() + addLen);
    if (needLf) raw.push_back('\n');
    raw += ef;
    raw.push_back('\t');
    raw += eb;
    raw.push_back('\n');
    return true;
}

inline std::vector<std::string> filterDeckNames(const std::vector<std::string> &files) {
    std::vector<std::string> names;
    names.reserve(files.size());
    for (const auto &f : files) {
        if (isDeckFileName(f)) names.push_back(deckNameFromFile(f));
    }
    std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b) {
        const size_t n = a.size() < b.size() ? a.size() : b.size();
        for (size_t i = 0; i < n; ++i) {
            const uint8_t ca = asciiLower(uint8_t(a[i]));
            const uint8_t cb = asciiLower(uint8_t(b[i]));
            if (ca != cb) return ca < cb;
        }
        if (a.size() != b.size()) return a.size() < b.size();
        return a < b;
    });
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}

inline uint32_t fnv1aStep(uint32_t h, uint8_t b) {
    h ^= b;
    h *= 16777619u;
    return h;
}

inline uint32_t fnv1a(const char *front, size_t frontLen, const char *back, size_t backLen) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < frontLen; ++i) h = fnv1aStep(h, uint8_t(front[i]));
    h = fnv1aStep(h, uint8_t('\t'));
    for (size_t i = 0; i < backLen; ++i) h = fnv1aStep(h, uint8_t(back[i]));
    return h;
}

inline uint32_t fnv1aEscaped(const char *front, size_t frontLen, const char *back, size_t backLen) {
    auto feed = [](uint32_t h, const char *s, size_t len) {
        for (size_t i = 0; i < len; ++i) {
            uint8_t ch = uint8_t(s[i]);
            if (ch == '\\' && i + 1 < len) {
                if (s[i + 1] == 'n') {
                    ch = '\n';
                    ++i;
                } else if (s[i + 1] == '\\') {
                    ch = '\\';
                    ++i;
                }
            }
            h = fnv1aStep(h, ch);
        }
        return h;
    };
    uint32_t h = feed(2166136261u, front, frontLen);
    h = fnv1aStep(h, uint8_t('\t'));
    return feed(h, back, backLen);
}

inline void formatHash(uint32_t h, char out[9]) {
    static constexpr char kHex[] = "0123456789abcdef";
    for (int i = 7; i >= 0; --i) {
        out[i] = kHex[h & 0xFu];
        h >>= 4;
    }
    out[8] = '\0';
}

inline bool parseHexHash(const char *s, size_t len, uint32_t &out) {
    if (len != 8) return false;
    uint32_t v = 0;
    for (size_t i = 0; i < 8; ++i) {
        const char c = s[i];
        uint32_t d = 0;
        if (c >= '0' && c <= '9') d = uint32_t(c - '0');
        else if (c >= 'a' && c <= 'f') d = uint32_t(10 + c - 'a');
        else if (c >= 'A' && c <= 'F') d = uint32_t(10 + c - 'A');
        else return false;
        v = (v << 4) | d;
    }
    out = v;
    return true;
}

inline size_t skipBom(const std::string &s) {
    if (s.size() >= 3 && uint8_t(s[0]) == 0xEF && uint8_t(s[1]) == 0xBB && uint8_t(s[2]) == 0xBF) return 3;
    return 0;
}

inline std::vector<uint32_t> parseProgress(const std::string &raw) {
    std::vector<uint32_t> hashes;
    size_t pos = skipBom(raw);
    const size_t n = raw.size();
    while (pos < n) {
        size_t end = raw.find('\n', pos);
        const size_t next = (end == std::string::npos) ? n : end + 1;
        if (end == std::string::npos) end = n;
        while (end > pos && raw[end - 1] == '\r') --end;
        uint32_t h = 0;
        if (parseHexHash(raw.data() + pos, end - pos, h)) hashes.push_back(h);
        pos = next;
    }
    std::sort(hashes.begin(), hashes.end());
    hashes.erase(std::unique(hashes.begin(), hashes.end()), hashes.end());
    return hashes;
}

inline bool hasHash(const std::vector<uint32_t> &sorted, uint32_t h) {
    return std::binary_search(sorted.begin(), sorted.end(), h);
}

struct CardSpan {
    uint32_t frontOff;
    uint32_t backOff;
    uint32_t hash;
    uint16_t frontLen;
    uint16_t backLen;
};

struct DeckSummary {
    std::string name;
    uint16_t total = 0;
    uint16_t known = 0;
};

inline DeckSummary summarizeDeck(const std::string &name, const std::string &deckRaw, const std::string &progressRaw) {
    DeckSummary sum{name, 0, 0};
    if (deckRaw.size() > kMaxDeckBytes) return sum;
    std::vector<uint32_t> cardHashes;
    size_t pos = skipBom(deckRaw);
    const size_t n = deckRaw.size();
    while (pos < n && cardHashes.size() < kMaxCards) {
        size_t end = deckRaw.find('\n', pos);
        const size_t next = (end == std::string::npos) ? n : end + 1;
        if (end == std::string::npos) end = n;
        while (end > pos && deckRaw[end - 1] == '\r') --end;
        if (end > pos) {
            const size_t tab = deckRaw.find('\t', pos);
            if (tab != std::string::npos && tab < end) {
                cardHashes.push_back(fnv1aEscaped(deckRaw.data() + pos, tab - pos,
                                                  deckRaw.data() + tab + 1, end - (tab + 1)));
            }
        }
        pos = next;
    }
    sum.total = uint16_t(cardHashes.size());
    if (!cardHashes.empty() && !progressRaw.empty()) {
        const auto prog = parseProgress(progressRaw);
        uint16_t k = 0;
        for (uint32_t h : cardHashes) {
            if (hasHash(prog, h)) ++k;
        }
        sum.known = k;
    }
    return sum;
}

struct Deck {
    std::string text;
    std::vector<CardSpan> cards;
    std::vector<uint8_t> known;
    bool progressDirty = false;

    void clear() {
        text.clear();
        text.shrink_to_fit();
        cards.clear();
        cards.shrink_to_fit();
        known.clear();
        known.shrink_to_fit();
        progressDirty = false;
    }

    bool loadFromString(std::string raw) {
        clear();
        if (raw.size() > kMaxDeckBytes) return false;
        const size_t origLen = raw.size();
        text = std::move(raw);
        text.push_back('\0');
        size_t pos = skipBom(text);
        if (pos > origLen) pos = origLen;
        size_t outPos = 0;

        auto unescapeInto = [&](size_t start, size_t stop) {
            const size_t off = outPos;
            for (size_t i = start; i < stop; ++i) {
                char c = text[i];
                if (c == '\\' && i + 1 < stop) {
                    if (text[i + 1] == 'n') {
                        c = '\n';
                        ++i;
                    } else if (text[i + 1] == '\\') {
                        c = '\\';
                        ++i;
                    }
                }
                text[outPos++] = c;
            }
            const size_t len = outPos - off;
            text[outPos++] = '\0';
            return std::pair<uint32_t, uint16_t>{uint32_t(off), uint16_t(len)};
        };

        while (pos < origLen && cards.size() < kMaxCards) {
            size_t end = pos;
            while (end < origLen && text[end] != '\n') ++end;
            const size_t next = (end < origLen) ? end + 1 : origLen;
            while (end > pos && text[end - 1] == '\r') --end;
            if (end > pos) {
                size_t tab = pos;
                while (tab < end && text[tab] != '\t') ++tab;
                if (tab < end) {
                    const auto f = unescapeInto(pos, tab);
                    const auto b = unescapeInto(tab + 1, end);
                    const uint32_t h = fnv1a(text.data() + f.first, f.second, text.data() + b.first, b.second);
                    cards.push_back({f.first, b.first, h, f.second, b.second});
                }
            }
            pos = next;
        }
        text.resize(outPos);
        text.shrink_to_fit();
        known.assign(cards.size(), 0);
        progressDirty = false;
        return true;
    }

    void applyProgress(const std::string &progressRaw) {
        const auto hashes = parseProgress(progressRaw);
        known.assign(cards.size(), 0);
        for (size_t i = 0; i < cards.size(); ++i) {
            if (hasHash(hashes, cards[i].hash)) known[i] = 1;
        }
        progressDirty = false;
    }

    std::string serializeProgress() const {
        std::vector<uint32_t> hashes;
        for (size_t i = 0; i < cards.size() && i < known.size(); ++i) {
            if (known[i]) hashes.push_back(cards[i].hash);
        }
        std::sort(hashes.begin(), hashes.end());
        hashes.erase(std::unique(hashes.begin(), hashes.end()), hashes.end());
        std::string out;
        out.reserve(hashes.size() * 9);
        char buf[9];
        for (uint32_t h : hashes) {
            formatHash(h, buf);
            out.append(buf, 8);
            out.push_back('\n');
        }
        return out;
    }

    size_t count() const { return cards.size(); }

    size_t knownCount() const {
        size_t n = 0;
        for (uint8_t k : known) {
            if (k) ++n;
        }
        return n;
    }

    size_t unknownCount() const { return count() - knownCount(); }

    const char *front(size_t i) const { return i < cards.size() ? text.c_str() + cards[i].frontOff : ""; }

    const char *back(size_t i) const { return i < cards.size() ? text.c_str() + cards[i].backOff : ""; }

    bool isKnown(size_t i) const { return i < known.size() && known[i] != 0; }

    void resetProgress() {
        bool changed = false;
        for (uint8_t &k : known) {
            if (k) {
                k = 0;
                changed = true;
            }
        }
        if (changed) progressDirty = true;
    }
};

struct Round {
    std::vector<uint16_t> queue;
    std::vector<uint16_t> missed;
    std::vector<uint8_t> missedFlag;
    uint16_t total = 0;
    uint16_t completed = 0;
    uint16_t firstTry = 0;
    bool showBackFirst = false;
    bool flipped = false;

    void clear() {
        queue.clear();
        missed.clear();
        missedFlag.clear();
        total = 0;
        completed = 0;
        firstTry = 0;
        flipped = false;
    }

    void startWithIndices(const Deck &deck, std::vector<uint16_t> indices, bool shuffle, bool backFirst,
                          uint32_t (*rng)() = nullptr) {
        if (shuffle && indices.size() > 1) {
            uint32_t fallback = 0x5EED1234u ^ uint32_t(indices.size());
            auto nextRand = [&]() -> uint32_t {
                if (rng) return rng();
                fallback ^= fallback << 13;
                fallback ^= fallback >> 17;
                fallback ^= fallback << 5;
                return fallback;
            };
            for (size_t i = indices.size() - 1; i > 0; --i) {
                const size_t j = size_t(nextRand() % uint32_t(i + 1));
                std::swap(indices[i], indices[j]);
            }
        }
        queue = std::move(indices);
        missed.clear();
        missedFlag.assign(deck.count(), 0);
        total = uint16_t(queue.size());
        completed = 0;
        firstTry = 0;
        showBackFirst = backFirst;
        flipped = false;
    }

    void start(const Deck &deck, bool includeKnown, bool shuffle, bool backFirst, uint32_t (*rng)() = nullptr) {
        std::vector<uint16_t> indices;
        indices.reserve(deck.count());
        for (size_t i = 0; i < deck.count(); ++i) {
            if (includeKnown || !deck.isKnown(i)) indices.push_back(uint16_t(i));
        }
        startWithIndices(deck, std::move(indices), shuffle, backFirst, rng);
    }

    bool empty() const { return queue.empty(); }

    uint16_t currentCard() const { return queue.empty() ? 0 : queue.front(); }

    uint16_t position() const {
        if (total == 0) return 0;
        return completed < total ? uint16_t(completed + 1) : total;
    }

    bool showingBack() const { return showBackFirst ? !flipped : flipped; }

    void flip() { flipped = !flipped; }

    void gradeAgain(Deck &deck) {
        if (queue.empty()) return;
        const uint16_t idx = queue.front();
        queue.erase(queue.begin());
        if (idx < missedFlag.size() && !missedFlag[idx]) {
            missedFlag[idx] = 1;
            missed.push_back(idx);
        }
        if (idx < deck.known.size() && deck.known[idx]) {
            deck.known[idx] = 0;
            deck.progressDirty = true;
        }
        const size_t insertPos = queue.size() < kAgainSpacing ? queue.size() : kAgainSpacing;
        queue.insert(queue.begin() + insertPos, idx);
        flipped = false;
    }

    void gradeGotIt(Deck &deck) {
        if (queue.empty()) return;
        const uint16_t idx = queue.front();
        queue.erase(queue.begin());
        ++completed;
        const bool wasMissed = idx < missedFlag.size() && missedFlag[idx] != 0;
        if (!wasMissed) {
            ++firstTry;
            if (idx < deck.known.size() && !deck.known[idx]) {
                deck.known[idx] = 1;
                deck.progressDirty = true;
            }
        }
        flipped = false;
    }
};

}
