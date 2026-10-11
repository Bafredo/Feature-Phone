#pragma once
#include <cstdint>

namespace Theme {
    // -------------------------------------------------------------
    // Display Dimensions (Portrait 240 x 320)
    // -------------------------------------------------------------
    constexpr int SCREEN_WIDTH  = 240;
    constexpr int SCREEN_HEIGHT = 320;

    // Layout Sections
    constexpr int STATUS_BAR_HEIGHT = 24;
    constexpr int CLOCK_BAR_HEIGHT  = 46;
    constexpr int SOFTKEY_BAR_HEIGHT = 24;
    constexpr int GRID_START_Y      = 72;

    // 3x3 App Grid Geometry
    constexpr int GRID_ROWS = 3;
    constexpr int GRID_COLS = 3;
    constexpr int TILE_WIDTH  = 68;
    constexpr int TILE_HEIGHT = 62;
    constexpr int GRID_MARGIN_X = 10;
    constexpr int GRID_GAP_X    = 8;
    constexpr int GRID_GAP_Y    = 8;
    constexpr int TILE_RADIUS   = 7;

    // -------------------------------------------------------------
    // Pure Black Color Palette (RGB888)
    // -------------------------------------------------------------
    // Canvas Background (Deep Matte Black)
    constexpr uint32_t COLOR_BG_CANVAS        = 0x0A0A0A;

    // Tile Cards
    constexpr uint32_t COLOR_TILE_BG          = 0x181818;
    constexpr uint32_t COLOR_TILE_BORDER      = 0x2A2A2A;

    // Focused Tile (Active D-Pad Cursor)
    constexpr uint32_t COLOR_TILE_FOCUSED_BG  = 0x242424;
    constexpr uint32_t COLOR_TILE_FOCUSED_BD  = 0xFFFFFF;

    // Typography & Glyphs
    constexpr uint32_t COLOR_TEXT_PRIMARY     = 0xFFFFFF;
    constexpr uint32_t COLOR_TEXT_SECONDARY   = 0xB4B4B4;
    constexpr uint32_t COLOR_TEXT_MUTED       = 0x707070;

    // Accents
    constexpr uint32_t COLOR_BATTERY_GAUGE    = 0x50DC78;
}
