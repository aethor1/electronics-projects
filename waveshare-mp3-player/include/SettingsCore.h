#pragma once
#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include "Theme.h"

namespace player {

template <class Visit> void eachSetting(const std::string &text, Visit visit) {
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const size_t equals = text.find('=', at);
        if (equals < end && text[at] != '#') {
            size_t last = end;
            while (last > equals + 1 && isspace(uint8_t(text[last - 1]))) --last;
            visit(text.substr(at, equals - at), text.substr(equals + 1, last - equals - 1));
        }
        at = end + 1;
    }
}

inline std::vector<std::string> splitList(const std::string &text) {
    std::vector<std::string> out;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find(',', at);
        if (end == std::string::npos) end = text.size();
        if (end > at) out.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    return out;
}

struct Settings {
    bool queue = false, remove = false, hasApps = false;
    std::vector<std::string> apps;
    ui::Theme theme;
};

inline uint32_t *themeColor(ui::Theme &theme, const std::string &name) {
    struct Entry { const char *name; uint32_t ui::Theme::*color; };
    static const Entry entries[] = {
        {"body", &ui::Theme::body}, {"panel", &ui::Theme::panel}, {"panelHi", &ui::Theme::panelHi},
        {"line", &ui::Theme::line}, {"ink", &ui::Theme::ink}, {"muted", &ui::Theme::muted},
        {"hi", &ui::Theme::hi}, {"card", &ui::Theme::card}, {"cardMid", &ui::Theme::cardMid},
        {"cardDim", &ui::Theme::cardDim}, {"cardInk", &ui::Theme::cardInk}, {"accent", &ui::Theme::accent},
        {"accentDown", &ui::Theme::accentDown}, {"danger", &ui::Theme::danger}};
    for (const Entry &entry : entries) if (name == entry.name) return &(theme.*entry.color);
    return nullptr;
}

inline Settings parseSettings(const std::string &text) {
    Settings settings;
    eachSetting(text, [&](const std::string &key, const std::string &value) {
        if (key == "queue") settings.queue = value == "1";
        else if (key == "delete") settings.remove = value == "1";
        else if (key == "apps") { settings.hasApps = true; settings.apps = splitList(value); }
        else if (key.compare(0, 6, "color.") == 0) {
            uint32_t *color = themeColor(settings.theme, key.substr(6));
            bool valid = color && value.size() == 6;
            for (char c : value) valid = valid && isxdigit(uint8_t(c));
            if (valid) *color = uint32_t(strtoul(value.c_str(), nullptr, 16));
        }
    });
    return settings;
}

struct UpdateInfo {
    std::string version, sha256;
    uint32_t size = 0;
    bool valid(uint32_t most) const {
        if (version.empty() || version.size() > 20 || sha256.size() != 64 || size < 65536 || size > most) return false;
        for (char c : sha256) if (!isdigit(uint8_t(c)) && (c < 'a' || c > 'f')) return false;
        return true;
    }
};

inline UpdateInfo parseUpdate(const std::string &text) {
    UpdateInfo info;
    eachSetting(text, [&](const std::string &key, const std::string &value) {
        if (key == "version") info.version = value;
        else if (key == "sha256") info.sha256 = value;
        else if (key == "size") info.size = uint32_t(strtoul(value.c_str(), nullptr, 10));
    });
    return info;
}

}
