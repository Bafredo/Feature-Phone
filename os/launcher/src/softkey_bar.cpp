#include "softkey_bar.h"
#include "theme.h"

SoftkeyBar::SoftkeyBar() = default;

void SoftkeyBar::setLabels(const std::string& left, const std::string& right) {
    leftLabel = left;
    rightLabel = right;
}

void SoftkeyBar::setLeftLabel(const std::string& left) {
    leftLabel = left;
}

void SoftkeyBar::setRightLabel(const std::string& right) {
    rightLabel = right;
}

void SoftkeyBar::render(Graphics& gfx) {
    int y = Theme::SCREEN_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT + 6;

    // Subtle divider above softkeys
    gfx.drawLine(0, Theme::SCREEN_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT,
                 Theme::SCREEN_WIDTH - 1, Theme::SCREEN_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT, 0x1A1A1A);

    // Left Softkey Label
    if (!leftLabel.empty()) {
        gfx.drawText(10, y, leftLabel, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
    }

    // Right Softkey Label
    if (!rightLabel.empty()) {
        int rw = gfx.getTextWidth(rightLabel, FontSize::MEDIUM);
        gfx.drawText(Theme::SCREEN_WIDTH - 10 - rw, y, rightLabel, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
    }
}
