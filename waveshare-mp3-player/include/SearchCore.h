#pragma once
#include <stdint.h>
#include <string>
#include <vector>
#include "PlaybackCore.h"

namespace player {

inline std::string searchKey(const std::string &text) {
    const std::string shown = displayText(text);
    std::string out;
    out.reserve(shown.size());
    bool space = false;
    for (char raw : shown) {
        if (raw == '\'') continue;
        unsigned char c = static_cast<unsigned char>(raw);
        if (c == '$') c = 's';
        else if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (space && !out.empty()) out += ' ';
            out += char(c);
            space = false;
        } else {
            space = true;
        }
    }
    return out;
}

inline bool startsWord(const std::string &text, const std::string &word) {
    for (size_t pos = 0; pos < text.size();) {
        if (text.compare(pos, word.size(), word) == 0) return true;
        const size_t next = text.find(' ', pos);
        if (next == std::string::npos) return false;
        pos = next + 1;
    }
    return false;
}

inline int searchRank(const TrackNames &names, const std::string &key) {
    if (key.empty()) return 0;
    const std::string title = searchKey(names.title), artist = searchKey(names.artist);
    bool allWordStarts = true;
    for (size_t pos = 0; pos < key.size();) {
        size_t end = key.find(' ', pos);
        if (end == std::string::npos) end = key.size();
        if (end == pos) { pos = end + 1; continue; }
        const std::string word = key.substr(pos, end - pos);
        if (title.find(word) == std::string::npos && artist.find(word) == std::string::npos) return -1;
        if (allWordStarts && !startsWord(title, word) && !startsWord(artist, word)) allWordStarts = false;
        pos = end < key.size() ? end + 1 : key.size();
    }
    if (title.compare(0, key.size(), key) == 0) return 0;
    return allWordStarts ? 1 : 2;
}

template<class NamesAt>
std::vector<uint16_t> searchSongs(size_t count, const std::string &query, NamesAt namesAt) {
    const std::string key = searchKey(query);
    std::vector<uint16_t> out;
    if (key.empty()) {
        out.reserve(count);
        for (size_t i = 0; i < count; ++i) out.push_back(uint16_t(i));
        return out;
    }
    std::vector<uint16_t> buckets[3];
    for (size_t i = 0; i < count; ++i) {
        const int rank = searchRank(namesAt(i), key);
        if (rank >= 0 && rank < 3) buckets[rank].push_back(uint16_t(i));
    }
    out.reserve(buckets[0].size() + buckets[1].size() + buckets[2].size());
    for (auto &b : buckets) out.insert(out.end(), b.begin(), b.end());
    return out;
}

}
