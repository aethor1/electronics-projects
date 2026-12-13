#pragma once
#include <stdint.h>

namespace ui {

struct Theme {
    uint32_t body = 0x12072B, panel = 0x1E0E45, panelHi = 0x321A6B, line = 0x3A2178;
    uint32_t ink = 0xF4EEFF, muted = 0x9C86CC, hi = 0xC9A6FF;
    uint32_t card = 0x43179B, cardMid = 0x6A3BC9, cardDim = 0xC3A5FF, cardInk = 0xFFFFFF;
    uint32_t accent = 0x7C2DF2, accentDown = 0x5B1CC0, danger = 0xFF5C8A;
};

extern Theme theme;

}
