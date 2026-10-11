#include "contacts_app.h"
#include "app_manager.h"
#include "calls_app.h"
#include "graphics.h"
#include "theme.h"
#include <iostream>
#include <algorithm>

static std::string toLowerStr(const std::string& str) {
    std::string s = str;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return std::tolower(c); });
    return s;
}

ContactsApp::ContactsApp() {
    contacts = {
        {"Alice Smith",       "+1 555-0123"},
        {"Bob Jones",         "+1 555-0188"},
        {"Charlie Brown",     "+1 555-0144"},
        {"Doctor Office",     "+1 555-0199"},
        {"Emergency (911)",   "911"},
        {"Mom",               "+1 555-0100"},
        {"Workplace",         "+1 555-0155"}
    };
    updateFilteredContacts();
}

void ContactsApp::updateFilteredContacts() {
    std::string query = toLowerStr(searchT9.getText());
    filteredContacts.clear();

    if (query.empty()) {
        filteredContacts = contacts;
    } else {
        for (const auto& c : contacts) {
            std::string nameLower = toLowerStr(c.name);
            if (nameLower.find(query) != std::string::npos || c.number.find(query) != std::string::npos) {
                filteredContacts.push_back(c);
            }
        }
    }
    selectedIndex = 0;
}

void ContactsApp::onLaunch() {
    selectedIndex = 0;
    searchT9.clear();
    updateFilteredContacts();
}

void ContactsApp::onClose() {
    selectedIndex = 0;
    searchT9.clear();
}

const char* ContactsApp::getRightSoftkeyLabel() const {
    if (!searchT9.isEmpty()) {
        return "Clear";
    }
    return "Back";
}

bool ContactsApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed) return false;

    // Immediately typing on keypad writes to search bar!
    if ((key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) || key == PhoneKey::KEY_STAR) {
        searchT9.handleKey(key);
        updateFilteredContacts();
        return true;
    }

    // Scroll as usual
    if (key == PhoneKey::NAV_DOWN) {
        if (selectedIndex + 1 < static_cast<int>(filteredContacts.size())) {
            selectedIndex++;
            return true;
        }
    } else if (key == PhoneKey::NAV_UP) {
        if (selectedIndex > 0) {
            selectedIndex--;
            return true;
        }
    } else if (key == PhoneKey::SOFTKEY_RIGHT) {
        if (!searchT9.isEmpty()) {
            searchT9.backspace();
            updateFilteredContacts();
            return true;
        }
        return false; // Let AppManager exit and clear backstack
    } else if (key == PhoneKey::KEY_CALL || key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
        if (!filteredContacts.empty()) {
            const auto& c = filteredContacts[selectedIndex];
            std::cout << "[Contacts] Calling: " << c.name << " (" << c.number << ")" << std::endl;

            auto callsAppPtr = std::dynamic_pointer_cast<CallsApp>(AppManager::getInstance().getApp("calls"));
            if (callsAppPtr) {
                AppManager::getInstance().closeCurrentApp();
                AppManager::getInstance().launchApp("calls");
                callsAppPtr->dialNumber(c.number);
                return true;
            }
        }
    }

    return false;
}

void ContactsApp::render(Graphics& gfx) {
    searchT9.tick();
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    // Header
    gfx.drawText(12, appTop + 8, "Phonebook Contacts", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

    // Search Bar
    int searchY = appTop + 28;
    int searchH = 24;
    gfx.fillRoundedRect(10, searchY, Theme::SCREEN_WIDTH - 20, searchH, 4, 0x141414);
    uint32_t searchBd = searchT9.isEmpty() ? 0x2A2A2A : 0x50DC78;
    gfx.drawRoundedRect(10, searchY, Theme::SCREEN_WIDTH - 20, searchH, 4, searchBd, 1);

    if (searchT9.isEmpty()) {
        gfx.drawText(18, searchY + 6, "Search: Type on keypad...", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    } else {
        std::string searchDisplay = "Search: " + searchT9.getDisplayText(true);
        gfx.drawText(18, searchY + 6, searchDisplay, Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
    }

    // Scrollable Filtered List
    int itemY = searchY + searchH + 8;
    if (filteredContacts.empty()) {
        gfx.drawTextCentered(0, itemY + 30, Theme::SCREEN_WIDTH, "No matching contacts", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
        return;
    }

    int visibleCount = 4;
    int scrollOffset = std::max(0, selectedIndex - 1);
    if (scrollOffset + visibleCount > static_cast<int>(filteredContacts.size())) {
        scrollOffset = std::max(0, static_cast<int>(filteredContacts.size()) - visibleCount);
    }

    for (int i = 0; i < visibleCount && (scrollOffset + i) < static_cast<int>(filteredContacts.size()); i++) {
        int idx = scrollOffset + i;
        const auto& c = filteredContacts[idx];
        bool isSelected = (idx == selectedIndex);

        uint32_t bg = isSelected ? 0x222222 : 0x121212;
        uint32_t bd = isSelected ? 0xFFFFFF : 0x282828;

        gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 36, 4, bg);
        gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 36, 4, bd, isSelected ? 2 : 1);

        gfx.drawText(20, itemY + 6, c.name, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
        gfx.drawText(20, itemY + 21, c.number, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);

        itemY += 42;
    }
}
