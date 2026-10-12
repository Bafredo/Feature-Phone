#include "settings_app.h"
#include "data_store.h"
#include "graphics.h"
#include "power_manager.h"
#include "theme.h"
#include <algorithm>
#include <iostream>
#include <sstream>

SettingsApp::SettingsApp() {
    items = {
        {"brightness", "Brightness", SettingType::SLIDER, 80, 10, 100, {}, ""},
        {"timeout",
         "Screen Timeout",
         SettingType::CHOICE,
         1,
         0,
         4,
         {"15s", "30s", "1m", "2m", "Never"},
         ""},
        {"timefmt", "Time Format", SettingType::CHOICE, 0, 0, 1, {"24-Hour", "12-Hour"}, ""},
        {"audio", "Audio controls", SettingType::INFO, 0, 0, 0, {}, "Hardware support pending"},
        {"battery", "Battery sensor", SettingType::INFO, 0, 0, 0, {}, "See measured status bar"},
        {"device", "About Phone", SettingType::INFO, 0, 0, 0, {}, "Pi Zero W / 512MB"}};
    auto saved = phone::data().read("settings", phone::Json::obj());
    for (auto &item : items)
        if (saved.at(item.id).type == phone::Json::Number)
            item.value = std::clamp(int(saved.at(item.id).integer()), item.minValue, item.maxValue);
    PowerManager power;
    if (!power.supportsBacklight())
        for (auto &item : items)
            if (item.id == "brightness") {
                item.type = SettingType::INFO;
                item.infoText = "Backlight control unavailable";
            }
}

void SettingsApp::onLaunch() {
    auto saved = phone::data().read("settings", phone::Json::obj());
    for (auto &item : items)
        if (saved.at(item.id).type == phone::Json::Number)
            item.value = std::clamp(int(saved.at(item.id).integer()), item.minValue, item.maxValue);
    selectedIndex = 0;
    scrollOffset = 0;
}

void SettingsApp::onClose() {
    selectedIndex = 0;
    scrollOffset = 0;
}

const char *SettingsApp::getLeftSoftkeyLabel() const {
    if (items.empty())
        return "Select";
    const auto &item = items[selectedIndex];
    switch (item.type) {
    case SettingType::TOGGLE:
        return "Toggle";
    case SettingType::SLIDER:
        return "Step";
    case SettingType::CHOICE:
        return "Change";
    case SettingType::INFO:
        return "Details";
    }
    return "Select";
}

int SettingsApp::getBrightness() const {
    for (const auto &it : items) {
        if (it.id == "brightness")
            return it.value;
    }
    return 80;
}

bool SettingsApp::is24HourFormat() const {
    for (const auto &it : items) {
        if (it.id == "timefmt")
            return (it.value == 0);
    }
    return true;
}

bool SettingsApp::isKeypadTonesEnabled() const {
    for (const auto &it : items) {
        if (it.id == "keytones")
            return (it.value == 1);
    }
    return true;
}

bool SettingsApp::isVibrationEnabled() const {
    for (const auto &it : items) {
        if (it.id == "vibrate")
            return (it.value == 1);
    }
    return true;
}

void SettingsApp::adjustSetting(int delta) {
    if (items.empty())
        return;
    auto &item = items[selectedIndex];
    int previous = item.value;

    if (item.type == SettingType::SLIDER) {
        int step = (item.maxValue - item.minValue > 20) ? 10 : 1;
        item.value = std::clamp(item.value + delta * step, item.minValue, item.maxValue);
        std::cout << "[Settings] Adjusted " << item.title << " to " << item.value << std::endl;
    } else if (item.type == SettingType::CHOICE) {
        int count = static_cast<int>(item.choices.size());
        if (count > 0) {
            item.value = (item.value + delta + count) % count;
            std::cout << "[Settings] Selected " << item.title << " -> " << item.choices[item.value]
                      << std::endl;
        }
    } else if (item.type == SettingType::TOGGLE) {
        item.value = (item.value == 0) ? 1 : 0;
        std::cout << "[Settings] Toggled " << item.title << " -> " << (item.value ? "ON" : "OFF")
                  << std::endl;
    }
    if (item.type != SettingType::INFO) {
        if (!phone::data().update(
                "settings", [&](phone::Json &j) { j[item.id] = item.value; }, phone::Json::obj())) {
            item.value = previous;
            status = phone::data().error;
            return;
        }
        status = "Saved";
    }
}

void SettingsApp::toggleSetting() {
    adjustSetting(1);
}

bool SettingsApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed)
        return false;

    constexpr int VISIBLE_ITEMS = 4;

    if (key == PhoneKey::NAV_DOWN) {
        if (selectedIndex + 1 < static_cast<int>(items.size())) {
            selectedIndex++;
            if (selectedIndex >= scrollOffset + VISIBLE_ITEMS) {
                scrollOffset = selectedIndex - VISIBLE_ITEMS + 1;
            }
            return true;
        }
    } else if (key == PhoneKey::NAV_UP) {
        if (selectedIndex > 0) {
            selectedIndex--;
            if (selectedIndex < scrollOffset) {
                scrollOffset = selectedIndex;
            }
            return true;
        }
    } else if (key == PhoneKey::NAV_LEFT) {
        adjustSetting(-1);
        return true;
    } else if (key == PhoneKey::NAV_RIGHT) {
        adjustSetting(1);
        return true;
    } else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
        toggleSetting();
        return true;
    }

    return false;
}

void SettingsApp::render(Graphics &gfx) {
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    // Header bar
    gfx.drawText(12, appTop + 6, "Settings & Preferences", Theme::COLOR_TEXT_SECONDARY,
                 FontSize::SMALL);
    gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

    constexpr int ITEM_H = 44;
    constexpr int ITEM_GAP = 5;
    constexpr int VISIBLE_ITEMS = 4;

    int startY = appTop + 28;
    int endIndex = std::min(static_cast<int>(items.size()), scrollOffset + VISIBLE_ITEMS);

    for (int i = scrollOffset; i < endIndex; i++) {
        const auto &item = items[i];
        bool isSelected = (i == selectedIndex);
        int itemY = startY + (i - scrollOffset) * (ITEM_H + ITEM_GAP);

        uint32_t bg = isSelected ? 0x202020 : 0x121212;
        uint32_t bd = isSelected ? 0xFFFFFF : 0x242424;

        gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, ITEM_H, 4, bg);
        gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, ITEM_H, 4, bd, isSelected ? 2 : 1);

        // Title
        gfx.drawText(18, itemY + 6, item.title, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);

        // Rendering specific controls
        switch (item.type) {
        case SettingType::SLIDER: {
            int barW = 80;
            int barH = 6;
            int barX = Theme::SCREEN_WIDTH - 20 - barW - 10;
            int barY = itemY + 28;

            // Track
            gfx.fillRoundedRect(barX, barY, barW, barH, 2, 0x333333);
            // Fill
            int range = item.maxValue - item.minValue;
            int progressW = (range > 0) ? ((item.value - item.minValue) * barW) / range : 0;
            if (progressW > 0) {
                gfx.fillRoundedRect(barX, barY, progressW, barH, 2, 0x50DC78);
            }

            // Numeric value string
            std::ostringstream valOss;
            valOss << item.value;
            if (item.maxValue == 100)
                valOss << "%";
            gfx.drawText(18, itemY + 26, valOss.str(), Theme::COLOR_TEXT_SECONDARY,
                         FontSize::SMALL);
            break;
        }
        case SettingType::TOGGLE: {
            int switchW = 44;
            int switchH = 20;
            int switchX = Theme::SCREEN_WIDTH - 20 - switchW - 8;
            int switchY = itemY + 13;

            uint32_t pillBg = (item.value == 1) ? 0x2E7D32 : 0x262626;
            uint32_t pillBorder = (item.value == 1) ? 0x50DC78 : 0x383838;
            const char *stateStr = (item.value == 1) ? "ON" : "OFF";
            uint32_t stateColor = (item.value == 1) ? 0xFFFFFF : Theme::COLOR_TEXT_MUTED;

            gfx.fillRoundedRect(switchX, switchY, switchW, switchH, 4, pillBg);
            gfx.drawRoundedRect(switchX, switchY, switchW, switchH, 4, pillBorder, 1);
            gfx.drawTextCentered(switchX, switchY + 4, switchW, stateStr, stateColor,
                                 FontSize::SMALL);
            break;
        }
        case SettingType::CHOICE: {
            std::string choiceStr = "< ";
            if (item.value >= 0 && item.value < static_cast<int>(item.choices.size())) {
                choiceStr += item.choices[item.value];
            }
            choiceStr += " >";
            gfx.drawText(18, itemY + 26, choiceStr, 0x50DC78, FontSize::SMALL);
            break;
        }
        case SettingType::INFO: {
            gfx.drawText(18, itemY + 26, item.infoText, Theme::COLOR_TEXT_SECONDARY,
                         FontSize::SMALL);
            break;
        }
        }
    }

    if (!status.empty())
        gfx.drawTextEllipsis(12, appTop + 250, 216, status, 0xE0B060, FontSize::SMALL);
    // Scroll indicator dots/bar on right edge if more items
    if (items.size() > VISIBLE_ITEMS) {
        int trackH = VISIBLE_ITEMS * (ITEM_H + ITEM_GAP) - ITEM_GAP;
        int trackY = startY;
        int trackX = Theme::SCREEN_WIDTH - 6;

        gfx.fillRect(trackX, trackY, 2, trackH, 0x202020);

        int thumbH = std::max(12, (VISIBLE_ITEMS * trackH) / static_cast<int>(items.size()));
        int thumbY = trackY + (scrollOffset * (trackH - thumbH)) /
                                  (static_cast<int>(items.size()) - VISIBLE_ITEMS);
        gfx.fillRect(trackX, thumbY, 2, thumbH, 0x888888);
    }
}
