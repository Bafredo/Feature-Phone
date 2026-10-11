#pragma once
#include <cstdint>

namespace FontData {
    // 5x8 ASCII bitmap font for SMALL text (ASCII 32 to 126)
    extern const uint8_t font5x8[95][5];

    // 8x12 ASCII bitmap font for MEDIUM text (ASCII 32 to 126)
    extern const uint8_t font8x12[95][12];

    // 16x24 Large Digits & Clock font ('0'-'9', ':', ' ', 'A', 'M', 'P')
    extern const uint16_t clockFont[16][24];
    int getClockGlyphIndex(char c);
}
