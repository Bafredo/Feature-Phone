#include "status_bar.h"
#include "theme.h"
#include <algorithm>

StatusBar::StatusBar() = default;

void StatusBar::updateClock(const std::string &timeStr) {
    clockText = timeStr;
}

void StatusBar::updateBattery(int percentage, bool isCharging) {
    batteryPercentage = percentage;
    batteryCharging = isCharging;
}

void StatusBar::updateCellularSignal(int bars) {
    signalBars = bars;
}

void StatusBar::updateWifiStatus(bool isConnected, bool isApMode) {
    wifiConnected = isConnected;
    wifiApMode = isApMode;
}

void StatusBar::setCarrierName(const std::string &name) {
    carrierName = name;
}

void StatusBar::render(Graphics &gfx) {
    // 1. Carrier / OS Name on Left
    gfx.drawTextEllipsis(10, 7, 150, carrierName, Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);

    // 2. Cellular Signal bars (x ~ 192)
    int sig_x = 192;
    for (int i = 0; i < 4; i++) {
        int bx = sig_x + i * 4;
        int bh = 3 + i * 2;
        int by = 16 - bh;
        uint32_t barColor = (i < signalBars) ? Theme::COLOR_TEXT_PRIMARY : Theme::COLOR_TEXT_MUTED;
        gfx.fillRect(bx, by, 2, bh, barColor);
    }

    // 3. Battery gauge (x ~ 212)
    int bat_x = 212;
    int bat_y = 8;
    int bat_w = 15;
    int bat_h = 9;

    // Body outline
    gfx.drawRect(bat_x, bat_y, bat_w, bat_h, Theme::COLOR_TEXT_SECONDARY);
    // Positive terminal tip
    gfx.fillRect(bat_x + bat_w, bat_y + 2, 2, bat_h - 4, Theme::COLOR_TEXT_SECONDARY);

    // Inner charge bar
    int inner_w =
        batteryPercentage < 0 ? 0 : ((bat_w - 3) * std::clamp(batteryPercentage, 0, 100)) / 100;
    if (batteryPercentage < 0)
        gfx.drawText(bat_x + 5, bat_y + 1, "?", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    if (inner_w > 0) {
        gfx.fillRect(bat_x + 2, bat_y + 2, inner_w, bat_h - 4, Theme::COLOR_BATTERY_GAUGE);
    }

    if (wifiConnected)
        gfx.drawText(171, 8, wifiApMode ? "AP" : "W", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    // Subtle divider below status bar
    gfx.drawLine(0, Theme::STATUS_BAR_HEIGHT - 1, Theme::SCREEN_WIDTH - 1,
                 Theme::STATUS_BAR_HEIGHT - 1, 0x1A1A1A);
}
