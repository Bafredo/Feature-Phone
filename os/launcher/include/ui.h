#pragma once
#include "graphics.h"
#include "theme.h"
#include <algorithm>
namespace ui {
constexpr uint32_t accent = 0x50DC78, muted = 0xB4B4B4, error = 0xE0B060;
inline void header(Graphics &g, const std::string &title, const std::string &hint = "") {
    g.drawTextEllipsis(12, Theme::STATUS_BAR_HEIGHT + 8, 216, title, 0xffffff, FontSize::MEDIUM);
    if (!hint.empty())
        g.drawTextEllipsis(12, Theme::STATUS_BAR_HEIGHT + 25, 216, hint, muted, FontSize::SMALL);
    g.drawLine(10, Theme::STATUS_BAR_HEIGHT + 39, 230, Theme::STATUS_BAR_HEIGHT + 39, 0x303030);
}
inline void card(Graphics &g, int y, bool selected, const std::string &title,
                 const std::string &subtitle) {
    g.fillRoundedRect(10, y, 220, 42, 5, selected ? 0x222222 : 0x141414);
    g.drawRoundedRect(10, y, 220, 42, 5, selected ? 0xffffff : 0x303030, selected ? 2 : 1);
    g.drawTextEllipsis(18, y + 8, 204, title, 0xffffff, FontSize::MEDIUM);
    g.drawTextEllipsis(18, y + 26, 204, subtitle, muted, FontSize::SMALL);
}
inline void message(Graphics &g, const std::string &text) {
    g.drawTextWrapped(12, Theme::STATUS_BAR_HEIGHT + 246, 216, 28, text, error, FontSize::SMALL);
}
} // namespace ui
