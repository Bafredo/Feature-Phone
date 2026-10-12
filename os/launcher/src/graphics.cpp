#include "graphics.h"
#include "extended_font.h"
#include "font.h"
#include "icons.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>

Graphics::Graphics() {
    clear();
}

Graphics::~Graphics() = default;

void Graphics::clear(uint32_t color) {
    for (int i = 0; i < Theme::SCREEN_WIDTH * Theme::SCREEN_HEIGHT; i++) {
        buffer[i] = color;
    }
}

void Graphics::drawPixel(int x, int y, uint32_t color) {
    if (x >= clipX && x < clipRight && y >= clipY && y < clipBottom) {
        buffer[y * Theme::SCREEN_WIDTH + x] = color;
    }
}

void Graphics::drawLine(int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true) {
        drawPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void Graphics::drawRect(int x, int y, int w, int h, uint32_t color) {
    for (int i = x; i < x + w; i++) {
        drawPixel(i, y, color);
        drawPixel(i, y + h - 1, color);
    }
    for (int j = y; j < y + h; j++) {
        drawPixel(x, j, color);
        drawPixel(x + w - 1, j, color);
    }
}

void Graphics::fillRect(int x, int y, int w, int h, uint32_t color) {
    for (int row = std::max(y, clipY); row < std::min(y + h, clipBottom); ++row)
        for (int col = std::max(x, clipX); col < std::min(x + w, clipRight); ++col)
            buffer[row * Theme::SCREEN_WIDTH + col] = color;
}

void Graphics::drawCircle(int xc, int yc, int r, uint32_t color) {
    int x = 0;
    int y = r;
    int d = 3 - 2 * r;

    auto draw8 = [&](int cx, int cy, int px, int py) {
        drawPixel(cx + px, cy + py, color);
        drawPixel(cx - px, cy + py, color);
        drawPixel(cx + px, cy - py, color);
        drawPixel(cx - px, cy - py, color);
        drawPixel(cx + py, cy + px, color);
        drawPixel(cx - py, cy + px, color);
        drawPixel(cx + py, cy - px, color);
        drawPixel(cx - py, cy - px, color);
    };

    draw8(xc, yc, x, y);
    while (y >= x) {
        x++;
        if (d > 0) {
            y--;
            d = d + 4 * (x - y) + 10;
        } else {
            d = d + 4 * x + 6;
        }
        draw8(xc, yc, x, y);
    }
}

void Graphics::fillCircle(int xc, int yc, int r, uint32_t color) {
    for (int y = -r; y <= r; y++) {
        int w = static_cast<int>(std::sqrt(r * r - y * y));
        for (int x = -w; x <= w; x++) {
            drawPixel(xc + x, yc + y, color);
        }
    }
}

void Graphics::fillRoundedRect(int x, int y, int w, int h, int r, uint32_t color) {
    if (r <= 0) {
        fillRect(x, y, w, h, color);
        return;
    }
    r = std::min(r, std::min(w / 2, h / 2));

    // Center rectangle
    fillRect(x + r, y, w - 2 * r, h, color);
    // Left & right rectangles
    fillRect(x, y + r, r, h - 2 * r, color);
    fillRect(x + w - r, y + r, r, h - 2 * r, color);

    // 4 Corner circles
    fillCircle(x + r, y + r, r, color);
    fillCircle(x + w - r - 1, y + r, r, color);
    fillCircle(x + r, y + h - r - 1, r, color);
    fillCircle(x + w - r - 1, y + h - r - 1, r, color);
}

void Graphics::drawRoundedRect(int x, int y, int w, int h, int r, uint32_t color, int borderWidth) {
    for (int b = 0; b < borderWidth; b++) {
        int cur_x = x + b;
        int cur_y = y + b;
        int cur_w = w - 2 * b;
        int cur_h = h - 2 * b;
        int cur_r = std::max(1, r - b);

        // Lines
        for (int i = cur_x + cur_r; i <= cur_x + cur_w - cur_r; i++) {
            drawPixel(i, cur_y, color);
            drawPixel(i, cur_y + cur_h - 1, color);
        }
        for (int j = cur_y + cur_r; j <= cur_y + cur_h - cur_r; j++) {
            drawPixel(cur_x, j, color);
            drawPixel(cur_x + cur_w - 1, j, color);
        }

        // Corner arcs
        auto drawArc8 = [&](int xc, int yc, int px, int py, int quad) {
            if (quad == 0) {
                drawPixel(xc + px, yc - py, color);
                drawPixel(xc + py, yc - px, color);
            } // Top-right
            if (quad == 1) {
                drawPixel(xc - px, yc - py, color);
                drawPixel(xc - py, yc - px, color);
            } // Top-left
            if (quad == 2) {
                drawPixel(xc - px, yc + py, color);
                drawPixel(xc - py, yc + px, color);
            } // Bottom-left
            if (quad == 3) {
                drawPixel(xc + px, yc + py, color);
                drawPixel(xc + py, yc + px, color);
            } // Bottom-right
        };

        int px = 0;
        int py = cur_r;
        int d = 3 - 2 * cur_r;
        while (py >= px) {
            drawArc8(cur_x + cur_w - cur_r - 1, cur_y + cur_r, px, py, 0);
            drawArc8(cur_x + cur_r, cur_y + cur_r, px, py, 1);
            drawArc8(cur_x + cur_r, cur_y + cur_h - cur_r - 1, px, py, 2);
            drawArc8(cur_x + cur_w - cur_r - 1, cur_y + cur_h - cur_r - 1, px, py, 3);
            px++;
            if (d > 0) {
                py--;
                d += 4 * (px - py) + 10;
            } else {
                d += 4 * px + 6;
            }
        }
    }
}

// ASCII plus Latin-1, GSM Greek letters and the euro sign. Other codepoints
// occupy exactly one replacement cell; the original UTF-8 stays in storage.
static std::string displayText(const std::string &input) {
    std::string out;
    for (size_t i = 0; i < input.size();) {
        unsigned char lead = input[i++];
        uint32_t cp = lead;
        int extra = 0;
        if (lead >= 0xf0) {
            cp = lead & 7;
            extra = 3;
        } else if (lead >= 0xe0) {
            cp = lead & 15;
            extra = 2;
        } else if (lead >= 0xc0) {
            cp = lead & 31;
            extra = 1;
        } else if (lead >= 128) {
            out += '?';
            continue;
        }
        bool valid = true;
        while (extra--) {
            if (i >= input.size() || (static_cast<unsigned char>(input[i]) & 0xc0) != 0x80) {
                valid = false;
                break;
            }
            cp = (cp << 6) | (static_cast<unsigned char>(input[i++]) & 63);
        }
        if (!valid) {
            out += '?';
            continue;
        }
        if (cp < 127)
            out += cp >= 32 || cp == 10 ? char(cp) : '?';
        else {
            auto found =
                std::find(ExtendedFont::codepoints.begin(), ExtendedFont::codepoints.end(), cp);
            out += found == ExtendedFont::codepoints.end()
                       ? '?'
                       : char(127 + std::distance(ExtendedFont::codepoints.begin(), found));
        }
    }
    return out;
}
int Graphics::getTextWidth(const std::string &text, FontSize size) const {
    return int(displayText(text).size()) * (size == FontSize::LARGE    ? 16
                                            : size == FontSize::MEDIUM ? 7
                                                                       : 6);
}
static std::string cellText(const std::string &cells) {
    std::string out;
    for (unsigned char c : cells) {
        uint32_t cp = c < 127 ? c : ExtendedFont::codepoints[c - 127];
        if (cp < 127)
            out += cp >= 32 || cp == 10 ? char(cp) : '?';
        else if (cp < 2048) {
            out += char(0xc0 | (cp >> 6));
            out += char(0x80 | (cp & 63));
        } else {
            out += char(0xe0 | (cp >> 12));
            out += char(0x80 | ((cp >> 6) & 63));
            out += char(0x80 | (cp & 63));
        }
    }
    return out;
}
void Graphics::setClip(int x, int y, int w, int h) {
    clipX = std::clamp(x, 0, Theme::SCREEN_WIDTH);
    clipY = std::clamp(y, 0, Theme::SCREEN_HEIGHT);
    clipRight = std::clamp(x + w, clipX, Theme::SCREEN_WIDTH);
    clipBottom = std::clamp(y + h, clipY, Theme::SCREEN_HEIGHT);
}
void Graphics::resetClip() {
    setClip(0, 0, Theme::SCREEN_WIDTH, Theme::SCREEN_HEIGHT);
}
void Graphics::drawTextEllipsis(int x, int y, int width, const std::string &input, uint32_t color,
                                FontSize size) {
    auto text = displayText(input);
    int unit = size == FontSize::LARGE ? 16 : size == FontSize::MEDIUM ? 7 : 6;
    int chars = std::max(0, width / unit);
    if (int(text.size()) > chars)
        text =
            chars >= 3 ? text.substr(0, size_t(chars - 3)) + "..." : text.substr(0, size_t(chars));
    drawText(x, y, cellText(text), color, size);
}
int Graphics::drawTextWrapped(int x, int y, int width, int height, const std::string &input,
                              uint32_t color, FontSize size, int skip) {
    auto text = displayText(input);
    int unit = size == FontSize::LARGE ? 16 : size == FontSize::MEDIUM ? 7 : 6;
    int lineH = size == FontSize::LARGE ? 28 : size == FontSize::MEDIUM ? 15 : 12;
    size_t chars = size_t(std::max(1, width / unit)), start = 0;
    std::vector<std::string> lines;
    while (start < text.size()) {
        size_t end = std::min(start + chars, text.size());
        size_t newline = text.find('\n', start);
        if (newline < end)
            end = newline;
        if (end < text.size() && end != newline) {
            size_t space = text.rfind(' ', end);
            if (space != std::string::npos && space > start)
                end = space;
        }
        lines.push_back(text.substr(start, end - start));
        start = end;
        if (start < text.size() && (text[start] == ' ' || text[start] == '\n'))
            ++start;
    }
    int visible = std::max(0, std::min(height, clipBottom - y) / lineH);
    skip = std::clamp(skip, 0, std::max(0, int(lines.size()) - visible));
    for (int i = skip; i < std::min(int(lines.size()), skip + visible); ++i) {
        drawText(x, y, cellText(lines[size_t(i)]), color, size);
        y += lineH;
    }
    return skip;
}

void Graphics::drawText(int x, int y, const std::string &input, uint32_t color, FontSize size) {
    auto text = displayText(input);
    if (size == FontSize::LARGE) {
        // Large Clock font (16x24)
        int cur_x = x;
        for (unsigned char c : text) {
            int g_idx = FontData::getClockGlyphIndex(c);
            const uint16_t *glyph = FontData::clockFont[g_idx];
            for (int row = 0; row < 24; row++) {
                uint16_t rowBits = glyph[row];
                for (int col = 0; col < 16; col++) {
                    if (rowBits & (1 << (15 - col))) {
                        drawPixel(cur_x + col, y + row, color);
                    }
                }
            }
            cur_x += 16;
        }
    } else if (size == FontSize::MEDIUM) {
        // 8x12 medium font (upscaled from 5x8 or cleanly spaced)
        int cur_x = x;
        for (unsigned char c : text) {
            if (c >= 32 && c <= 126) {
                const uint8_t *colBytes = FontData::font5x8[c - 32];
                for (int col = 0; col < 5; col++) {
                    uint8_t bits = colBytes[col];
                    for (int row = 0; row < 7; row++) {
                        if (bits & (1 << row)) {
                            // Scale 1.5x / draw crisp 1-pixel block
                            drawPixel(cur_x + col, y + row, color);
                            drawPixel(cur_x + col, y + row + 1, color);
                        }
                    }
                }
            }
            if (c >= 127 && size_t(c - 127) < ExtendedFont::rows.size())
                for (int row = 0; row < 10; ++row)
                    for (int col = 0; col < 6; ++col)
                        if (ExtendedFont::rows[c - 127][row] & (1 << col))
                            drawPixel(cur_x + col, y + row, color);
            cur_x += 7;
        }
    } else {
        // 5x8 small font
        int cur_x = x;
        for (unsigned char c : text) {
            if (c >= 32 && c <= 126) {
                const uint8_t *colBytes = FontData::font5x8[c - 32];
                for (int col = 0; col < 5; col++) {
                    uint8_t bits = colBytes[col];
                    for (int row = 0; row < 8; row++) {
                        if (bits & (1 << row)) {
                            drawPixel(cur_x + col, y + row, color);
                        }
                    }
                }
            }
            if (c >= 127 && size_t(c - 127) < ExtendedFont::rows.size())
                for (int row = 0; row < 10; ++row)
                    for (int col = 0; col < 6; ++col)
                        if (ExtendedFont::rows[c - 127][row] & (1 << col))
                            drawPixel(cur_x + col, y + row, color);
            cur_x += 6;
        }
    }
}

void Graphics::drawTextCentered(int x, int y, int w, const std::string &text, uint32_t color,
                                FontSize size) {
    int tw = getTextWidth(text, size);
    int cx = x + (w - tw) / 2;
    drawText(cx, y, text, color, size);
}

void Graphics::savePPM(const std::string &filename) const {
    FILE *f = fopen(filename.c_str(), "wb");
    if (!f)
        throw std::runtime_error("cannot write screenshot: " + filename);
    fprintf(f, "P6\n%d %d\n255\n", Theme::SCREEN_WIDTH, Theme::SCREEN_HEIGHT);
    for (int i = 0; i < Theme::SCREEN_WIDTH * Theme::SCREEN_HEIGHT; i++) {
        uint32_t px = buffer[i];
        uint8_t rgb[3] = {static_cast<uint8_t>((px >> 16) & 0xFF),
                          static_cast<uint8_t>((px >> 8) & 0xFF), static_cast<uint8_t>(px & 0xFF)};
        fwrite(rgb, 1, 3, f);
    }
    bool ok = !ferror(f);
    if (fclose(f) != 0)
        ok = false;
    if (!ok)
        throw std::runtime_error("screenshot write failed");
}

void Graphics::drawBitmap1Bit(int x, int y, int w, int h, const uint8_t *bitmap, uint32_t color) {
    if (!bitmap)
        return;
    int byteWidth = (w + 7) / 8;
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            uint8_t b = bitmap[j * byteWidth + (i / 8)];
            if (b & (0x80 >> (i % 8))) {
                drawPixel(x + i, y + j, color);
            }
        }
    }
}

void Graphics::drawIcon(IconType icon, int cx, int cy, uint32_t color, int /*scale*/) {
    const uint8_t *bmp = nullptr;
    switch (icon) {
    case IconType::CALLS:
        bmp = ICON_CALLS_24x24;
        break;
    case IconType::SMS:
        bmp = ICON_SMS_24x24;
        break;
    case IconType::CONTACTS:
        bmp = ICON_CONTACTS_24x24;
        break;
    case IconType::EMAIL:
        bmp = ICON_EMAIL_24x24;
        break;
    case IconType::INTERNET:
        bmp = ICON_INTERNET_24x24;
        break;
    case IconType::CALCULATOR:
        bmp = ICON_CALCULATOR_24x24;
        break;
    case IconType::CLOCK:
        bmp = ICON_CLOCK_24x24;
        break;
    case IconType::ALARMS:
        bmp = ICON_ALARMS_24x24;
        break;
    case IconType::SETTINGS:
        bmp = ICON_SETTINGS_24x24;
        break;
    case IconType::WIFI:
        bmp = ICON_WIFI_24x24;
        break;
    case IconType::STK:
        bmp = ICON_STK_24x24;
        break;
    case IconType::FILES:
        bmp = ICON_FILES_24x24;
        break;
    case IconType::MUSIC:
        bmp = ICON_MUSIC_24x24;
        break;
    default:
        break;
    }

    if (bmp) {
        // Draw 24x24 icon centered at (cx, cy)
        drawBitmap1Bit(cx - 12, cy - 12, 24, 24, bmp, color);
    }
}
