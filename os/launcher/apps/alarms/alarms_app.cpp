#include "alarms_app.h"
#include "graphics.h"
#include "theme.h"
#include <iomanip>
#include <sstream>
#include <iostream>

AlarmsApp::AlarmsApp() {
    alarms = {
        {7,  0, "Morning Alarm", true},
        {8, 30, "Work Shift",    false},
        {12, 30, "Lunch Break",   false},
        {22,  0, "Bedtime",       true}
    };
}

void AlarmsApp::onLaunch() {
    selectedAlarmIndex = 0;
}

void AlarmsApp::onClose() {
    selectedAlarmIndex = 0;
}

bool AlarmsApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed) return false;

    if (key == PhoneKey::NAV_DOWN) {
        if (selectedAlarmIndex + 1 < static_cast<int>(alarms.size())) {
            selectedAlarmIndex++;
            return true;
        }
    } else if (key == PhoneKey::NAV_UP) {
        if (selectedAlarmIndex > 0) {
            selectedAlarmIndex--;
            return true;
        }
    } else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
        // Toggle active alarm
        alarms[selectedAlarmIndex].enabled = !alarms[selectedAlarmIndex].enabled;
        std::cout << "[Alarms] Toggled: " << alarms[selectedAlarmIndex].label
                  << " -> " << (alarms[selectedAlarmIndex].enabled ? "ON" : "OFF") << std::endl;
        return true;
    } else if (key == PhoneKey::NAV_RIGHT) {
        // Quick adjust: add 15 minutes
        alarms[selectedAlarmIndex].minute = (alarms[selectedAlarmIndex].minute + 15) % 60;
        return true;
    } else if (key == PhoneKey::NAV_LEFT) {
        // Quick adjust: sub 15 minutes
        alarms[selectedAlarmIndex].minute = (alarms[selectedAlarmIndex].minute - 15 + 60) % 60;
        return true;
    }

    return false;
}

void AlarmsApp::render(Graphics& gfx) {
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    // Header
    gfx.drawText(12, appTop + 8, "Alarms & Reminders", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

    int itemY = appTop + 30;
    for (size_t i = 0; i < alarms.size(); i++) {
        const auto& a = alarms[i];
        bool isSelected = (static_cast<int>(i) == selectedAlarmIndex);

        uint32_t bg = isSelected ? 0x222222 : 0x121212;
        uint32_t bd = isSelected ? 0xFFFFFF : 0x282828;

        gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 48, 5, bg);
        gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 48, 5, bd, isSelected ? 2 : 1);

        // Time format: HH:MM
        std::ostringstream oss;
        oss << std::setfill('0') << std::setw(2) << a.hour << ":"
            << std::setfill('0') << std::setw(2) << a.minute;
        gfx.drawText(20, itemY + 8, oss.str(), Theme::COLOR_TEXT_PRIMARY, FontSize::LARGE);

        // Label below time
        gfx.drawText(20, itemY + 32, a.label, Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);

        // Toggle Switch badge on right
        int switchX = Theme::SCREEN_WIDTH - 58;
        int switchY = itemY + 14;
        uint32_t switchBg = a.enabled ? 0x2E7D32 : 0x262626;
        uint32_t switchTextCol = a.enabled ? 0xFFFFFF : Theme::COLOR_TEXT_MUTED;
        gfx.fillRoundedRect(switchX, switchY, 40, 20, 4, switchBg);
        gfx.drawRoundedRect(switchX, switchY, 40, 20, 4, a.enabled ? 0x50DC78 : 0x3A3A3A, 1);
        gfx.drawTextCentered(switchX, switchY + 4, 40, a.enabled ? "ON" : "OFF", switchTextCol, FontSize::SMALL);

        itemY += 56;
    }

    // Help hints
    int hintY = appTop + 258;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH, "Press OK to Toggle Alarm", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
}
