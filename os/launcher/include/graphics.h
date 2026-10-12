#pragma once
#include "theme.h"
#include <cstdint>
#include <string>

enum class FontSize {
    SMALL,  // ~8px height (status bar, subtitles)
    MEDIUM, // ~12px height (labels, softkeys)
    LARGE   // ~24px height (clock, numbers)
};

enum class IconType {
    CALLS,
    SMS,
    CONTACTS,
    EMAIL,
    INTERNET,
    CALCULATOR,
    CLOCK,
    ALARMS,
    SETTINGS,
    WIFI,
    STK,
    FILES,
    MUSIC,
    BATTERY,
    SIGNAL
};

class Graphics {
  public:
    Graphics();
    ~Graphics();

    // Framebuffer access (240 x 320 in 32-bit ARGB/XRGB)
    uint32_t *getBuffer() {
        return buffer;
    }
    static constexpr int getWidth() {
        return Theme::SCREEN_WIDTH;
    }
    static constexpr int getHeight() {
        return Theme::SCREEN_HEIGHT;
    }

    // Clear
    void clear(uint32_t color = Theme::COLOR_BG_CANVAS);

    // Primitives
    void drawPixel(int x, int y, uint32_t color);
    void drawLine(int x0, int y0, int x1, int y1, uint32_t color);
    void drawRect(int x, int y, int w, int h, uint32_t color);
    void fillRect(int x, int y, int w, int h, uint32_t color);
    void drawRoundedRect(int x, int y, int w, int h, int r, uint32_t color, int borderWidth = 1);
    void fillRoundedRect(int x, int y, int w, int h, int r, uint32_t color);
    void drawCircle(int xc, int yc, int r, uint32_t color);
    void fillCircle(int xc, int yc, int r, uint32_t color);

    void setClip(int x, int y, int w, int h);
    void resetClip();
    void drawTextEllipsis(int x, int y, int width, const std::string &text, uint32_t color,
                          FontSize size = FontSize::MEDIUM);
    int drawTextWrapped(int x, int y, int width, int height, const std::string &text,
                        uint32_t color, FontSize size = FontSize::MEDIUM, int skipLines = 0);
    // Text rendering
    void drawText(int x, int y, const std::string &text, uint32_t color,
                  FontSize size = FontSize::MEDIUM);
    void drawTextCentered(int x, int y, int w, const std::string &text, uint32_t color,
                          FontSize size = FontSize::MEDIUM);
    int getTextWidth(const std::string &text, FontSize size = FontSize::MEDIUM) const;

    // Bitmap rendering (1-bit mask, 1 = color, 0 = transparent)
    void drawBitmap1Bit(int x, int y, int w, int h, const uint8_t *bitmap, uint32_t color);

    // Export Framebuffer screenshot
    void savePPM(const std::string &filename) const;

    // Vector Icon rendering
    void drawIcon(IconType icon, int cx, int cy, uint32_t color, int scale = 1);

  private:
    int clipX = 0, clipY = 0, clipRight = Theme::SCREEN_WIDTH, clipBottom = Theme::SCREEN_HEIGHT;
    uint32_t buffer[Theme::SCREEN_WIDTH * Theme::SCREEN_HEIGHT];
};
