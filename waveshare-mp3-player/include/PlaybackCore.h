#pragma once
#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <string>
#include <utility>
#include <vector>

namespace player {

struct Mp3Frame {
    uint32_t sampleRate = 0, bitrate = 0, samples = 0, bytes = 0, sideInfo = 0;
    uint8_t version = 0;
};

inline bool parseMp3Frame(const uint8_t *h, Mp3Frame &frame) {
    static const uint16_t kRates1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    static const uint16_t kRates2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    static const uint32_t kSampleRates[] = {44100, 48000, 32000};
    if (h[0] != 0xFF || (h[1] & 0xE0) != 0xE0) return false;
    const unsigned version = (h[1] >> 3) & 3, layer = (h[1] >> 1) & 3;
    const unsigned rate = h[2] >> 4, sample = (h[2] >> 2) & 3;
    if (version == 1 || layer != 1 || rate == 0 || rate == 15 || sample == 3) return false;
    const bool v1 = version == 3, mono = (h[3] >> 6) == 3;
    frame.version = uint8_t(version);
    frame.sampleRate = kSampleRates[sample] >> (v1 ? 0 : version == 2 ? 1 : 2);
    frame.bitrate = (v1 ? kRates1 : kRates2)[rate] * 1000u;
    frame.samples = v1 ? 1152 : 576;
    frame.bytes = frame.samples / 8 * frame.bitrate / frame.sampleRate + ((h[2] >> 1) & 1);
    frame.sideInfo = v1 ? (mono ? 17 : 32) : (mono ? 9 : 17);
    return true;
}

inline size_t findMp3Frame(const uint8_t *data, size_t size, Mp3Frame &frame) {
    for (size_t i = 0; i + 4 <= size; ++i) {
        if (!parseMp3Frame(data + i, frame)) continue;
        const size_t next = i + frame.bytes;
        Mp3Frame second;
        if (next + 4 > size) {
            if (i == 0) return i;
            continue;
        }
        if (parseMp3Frame(data + next, second) && second.sampleRate == frame.sampleRate && second.version == frame.version) return i;
    }
    return size;
}

struct Mp3Info {
    uint32_t durationMs = 0, audioStart = 0, audioBytes = 0;
    bool hasToc = false;
    uint8_t toc[100] = {};
};

inline uint32_t readBe32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

inline Mp3Info readMp3Info(const uint8_t *data, size_t size, uint32_t start, uint32_t fileBytes) {
    Mp3Info info;
    Mp3Frame frame;
    const size_t at = findMp3Frame(data, size, frame);
    if (at >= size || start + at >= fileBytes) return info;
    info.audioStart = uint32_t(start + at);
    info.audioBytes = fileBytes - info.audioStart;
    info.durationMs = uint32_t(uint64_t(info.audioBytes) * 8000 / frame.bitrate);
    const size_t tag = at + 4 + frame.sideInfo;
    if (tag + 8 > size || (memcmp(data + tag, "Xing", 4) && memcmp(data + tag, "Info", 4))) return info;
    const uint32_t flags = readBe32(data + tag + 4);
    size_t field = tag + 8;
    if ((flags & 1) && field + 4 <= size) {
        const uint32_t frames = readBe32(data + field);
        if (frames) info.durationMs = uint32_t(uint64_t(frames) * frame.samples * 1000 / frame.sampleRate);
        field += 4;
    }
    if ((flags & 2) && field + 4 <= size) {
        const uint32_t bytes = readBe32(data + field);
        if (bytes && bytes <= info.audioBytes) info.audioBytes = bytes;
        field += 4;
    }
    if ((flags & 4) && field + 100 <= size) {
        memcpy(info.toc, data + field, 100);
        info.hasToc = true;
        for (int i = 1; i < 100; ++i) info.hasToc &= info.toc[i] >= info.toc[i - 1];
    }
    return info;
}

inline uint32_t mp3OffsetAt(const Mp3Info &info, uint32_t ms) {
    if (!info.durationMs || !info.audioBytes) return info.audioStart;
    if (ms >= info.durationMs) ms = info.durationMs - 1;
    if (!info.hasToc) return info.audioStart + uint32_t(uint64_t(info.audioBytes) * ms / info.durationMs);
    const uint64_t scaled = uint64_t(ms) * 100;
    const unsigned slot = unsigned(scaled / info.durationMs);
    const uint64_t rest = scaled % info.durationMs;
    const uint64_t a = info.toc[slot], b = slot < 99 ? info.toc[slot + 1] : 256;
    const uint64_t numerator = a * info.durationMs + (b - a) * rest;
    return info.audioStart + uint32_t(numerator * info.audioBytes / (uint64_t(info.durationMs) * 256));
}

inline std::string displayText(const std::string &in) {
    static const char kLatin1[] =
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string out;
    for (size_t i = 0; i < in.size();) {
        const uint8_t c = uint8_t(in[i]);
        uint32_t code = c;
        size_t length = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (i + length > in.size()) length = 1;
        if (length > 1) {
            code = c & (0x7F >> length);
            for (size_t k = 1; k < length; ++k) code = (code << 6) | (uint8_t(in[i + k]) & 0x3F);
        }
        i += length;
        if (c < 0x80) { if (c >= 0x20 && c != 0x7F) out += char(c); }
        else if (length == 1) continue;
        else if (code == 0xC6) out += "AE";
        else if (code == 0xE6) out += "ae";
        else if (code == 0xDF) out += "ss";
        else if (code >= 0xC0 && code <= 0xFF) out += kLatin1[code - 0xC0];
        else if (code == 0x152) out += "OE";
        else if (code == 0x153) out += "oe";
        else if (code == 0x2018 || code == 0x2019) out += '\'';
        else if (code == 0x201C || code == 0x201D) out += '"';
        else if (code >= 0x2010 && code <= 0x2015) out += '-';
        else if (code == 0x2026) out += "...";
        else if (code == 0x2605 || code == 0x2606) out += '*';
        else if (code == 0x2661 || code == 0x2665 || code == 0x2764) out += "<3";
        else if (code == 0xA0) out += ' ';
    }
    return out;
}

struct TrackNames { std::string artist, title; };

inline TrackNames trackNames(const std::string &path) {
    const size_t slash = path.rfind('/');
    std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
    if (base.size() > 4 && !strcasecmp(base.c_str() + base.size() - 4, ".mp3")) base.resize(base.size() - 4);
    std::string folder;
    if (slash != std::string::npos && slash > 0) {
        const size_t parent = path.rfind('/', slash - 1);
        folder = path.substr(parent == std::string::npos ? 0 : parent + 1, slash - (parent == std::string::npos ? 0 : parent + 1));
        if (!strcasecmp(folder.c_str(), "Music")) folder.clear();
    }
    const size_t dash = base.find(" - ");
    const bool split = dash != std::string::npos && dash > 0 && dash + 3 < base.size();
    TrackNames names;
    if (folder.empty()) {
        names.artist = split ? base.substr(0, dash) : "";
        names.title = split ? base.substr(dash + 3) : base;
    } else {
        names.artist = folder;
        names.title = split && base.compare(0, dash, folder) == 0 ? base.substr(dash + 3) : base;
    }
    names.artist = displayText(names.artist);
    names.title = displayText(names.title);
    return names;
}

inline std::string m3uTrackPath(std::string line, const std::string &base) {
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
    while (!line.empty() && isspace(uint8_t(line.back()))) line.pop_back();
    while (!line.empty() && isspace(uint8_t(line.front()))) line.erase(0, 1);
    if (line.empty() || line[0] == '#') return "";
    for (char &c : line) if (c == '\\') c = '/';
    if (line.size() > 2 && line[1] == ':' && line[2] == '/') line.erase(0, 2);
    if (line[0] != '/') line = base + "/" + line;
    std::vector<std::string> parts;
    for (size_t at = 0; at < line.size();) {
        size_t next = line.find('/', at);
        if (next == std::string::npos) next = line.size();
        const std::string part = line.substr(at, next - at);
        if (part == "..") { if (!parts.empty()) parts.pop_back(); }
        else if (!part.empty() && part != ".") parts.push_back(part);
        at = next + 1;
    }
    std::string path;
    for (const std::string &part : parts) path += "/" + part;
    return path;
}

inline void removeIndex(std::vector<uint16_t> &indexes, size_t removed) {
    size_t out = 0;
    for (uint16_t index : indexes)
        if (index != removed) indexes[out++] = uint16_t(index > removed ? index - 1 : index);
    indexes.resize(out);
}

class PlayOrder {
public:
    void reset(size_t count, size_t current, bool shuffle, uint32_t seed) {
        order_.resize(count);
        for (size_t i = 0; i < count; ++i) order_[i] = uint16_t(i);
        shuffle_ = shuffle;
        at_ = current < count ? current : 0;
        if (!shuffle || count < 2) return;
        uint32_t state = seed ? seed : 1;
        for (size_t i = count - 1; i > 0; --i) {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            std::swap(order_[i], order_[state % (i + 1)]);
        }
        for (size_t i = 0; i < count; ++i) if (order_[i] == at_) { std::swap(order_[0], order_[i]); break; }
        at_ = 0;
    }
    size_t step(int direction) {
        if (order_.empty()) return 0;
        at_ = direction > 0 ? (at_ + 1) % order_.size() : (at_ + order_.size() - 1) % order_.size();
        return order_[at_];
    }
    size_t position() const { return order_.empty() ? 0 : order_[at_]; }
    size_t size() const { return order_.size(); }
    bool shuffled() const { return shuffle_; }
private:
    std::vector<uint16_t> order_;
    size_t at_ = 0;
    bool shuffle_ = false;
};

}
