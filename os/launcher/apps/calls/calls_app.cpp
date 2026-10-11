#include "calls_app.h"
#include "graphics.h"
#include "theme.h"
#include <chrono>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <algorithm>

static uint64_t getNowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static std::string toLowerStr(const std::string& str) {
    std::string s = str;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return std::tolower(c); });
    return s;
}

CallsApp::CallsApp() {
    callLogs = {
        {"Alice Smith",     "+1 555-0123", "11:42 AM", LogType::MISSED},
        {"Bob Jones",       "+1 555-0188", "10:15 AM", LogType::INCOMING},
        {"Mom",             "+1 555-0100", "Yesterday", LogType::OUTGOING},
        {"Unknown Caller",  "+1 555-0199", "Oct 10",   LogType::MISSED},
        {"Charlie Brown",   "+1 555-0144", "Oct 09",   LogType::OUTGOING}
    };

    contacts = {
        {"Alice Smith",     "+1 555-0123"},
        {"Bob Jones",       "+1 555-0188"},
        {"Charlie Brown",   "+1 555-0144"},
        {"Doctor Office",   "+1 555-0199"},
        {"Emergency (911)", "911"},
        {"Mom",             "+1 555-0100"},
        {"Workplace",       "+1 555-0155"}
    };

    updateFilteredContacts();
}

void CallsApp::updateFilteredContacts() {
    std::string query = toLowerStr(contactSearchT9.getText());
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
    selectedContactIndex = 0;
}

void CallsApp::onLaunch() {
    activeTab = CallsTab::DIALER;
    callState = CallState::IDLE;
    dialedNumber.clear();
    selectedLogIndex = 0;
    selectedContactIndex = 0;
    contactSearchT9.clear();
    updateFilteredContacts();
}

void CallsApp::onClose() {
    dialedNumber.clear();
    contactSearchT9.clear();
    callState = CallState::IDLE;
}

void CallsApp::dialNumber(const std::string& num) {
    dialedNumber = num;
    callState = CallState::CALLING;
    callStartTimeMs = getNowMs();
}

const char* CallsApp::getLeftSoftkeyLabel() const {
    if (callState != CallState::IDLE) {
        return "Mute";
    }

    if (activeTab == CallsTab::DIALER) {
        return dialedNumber.empty() ? "Options" : "Call";
    } else {
        return "Call";
    }
}

const char* CallsApp::getRightSoftkeyLabel() const {
    if (callState != CallState::IDLE) {
        return "End";
    }

    if (activeTab == CallsTab::DIALER && !dialedNumber.empty()) {
        return "Clear";
    }

    if (activeTab == CallsTab::CONTACTS && !contactSearchT9.isEmpty()) {
        return "Clear";
    }

    return "Back";
}

bool CallsApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed) return false;

    // 1. In-Call Handling
    if (callState != CallState::IDLE) {
        if (key == PhoneKey::KEY_END || key == PhoneKey::SOFTKEY_RIGHT) {
            std::cout << "[Calls] Call ended by user" << std::endl;
            callState = CallState::IDLE;
            return true;
        }
        return false;
    }

    // 2. Carousel Tab Traversal with Side Arrow Buttons (Left / Right)
    if (key == PhoneKey::NAV_RIGHT) {
        int nextTab = (static_cast<int>(activeTab) + 1) % 3;
        activeTab = static_cast<CallsTab>(nextTab);
        return true;
    } else if (key == PhoneKey::NAV_LEFT) {
        int prevTab = (static_cast<int>(activeTab) - 1 + 3) % 3;
        activeTab = static_cast<CallsTab>(prevTab);
        return true;
    }

    // 3. Tab-specific actions
    switch (activeTab) {
        case CallsTab::DIALER: {
            if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
                int num = static_cast<int>(key) - static_cast<int>(PhoneKey::NUM_0);
                dialedNumber += std::to_string(num);
                return true;
            } else if (key == PhoneKey::KEY_STAR) {
                dialedNumber += "*";
                return true;
            } else if (key == PhoneKey::KEY_HASH) {
                dialedNumber += "#";
                return true;
            } else if (key == PhoneKey::SOFTKEY_RIGHT) {
                if (!dialedNumber.empty()) {
                    dialedNumber.pop_back(); // Backspace digit
                    return true;
                }
                return false; // Exit app via AppManager backstack removal
            } else if (key == PhoneKey::KEY_CALL || (key == PhoneKey::SOFTKEY_LEFT && !dialedNumber.empty())) {
                if (!dialedNumber.empty()) {
                    dialNumber(dialedNumber);
                    std::cout << "[Calls] Dialing number: " << dialedNumber << std::endl;
                    return true;
                }
            }
            break;
        }

        case CallsTab::CALL_LOGS: {
            if (key == PhoneKey::NAV_DOWN) {
                if (selectedLogIndex + 1 < static_cast<int>(callLogs.size())) {
                    selectedLogIndex++;
                    return true;
                }
            } else if (key == PhoneKey::NAV_UP) {
                if (selectedLogIndex > 0) {
                    selectedLogIndex--;
                    return true;
                }
            } else if (key == PhoneKey::KEY_CALL || key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
                if (!callLogs.empty()) {
                    dialNumber(callLogs[selectedLogIndex].number);
                    std::cout << "[Calls] Calling log contact: " << callLogs[selectedLogIndex].name << std::endl;
                    return true;
                }
            }
            break;
        }

        case CallsTab::CONTACTS: {
            // Typing immediately searches!
            if ((key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) || key == PhoneKey::KEY_STAR) {
                contactSearchT9.handleKey(key);
                updateFilteredContacts();
                return true;
            }

            // Scroll through contacts
            if (key == PhoneKey::NAV_DOWN) {
                if (selectedContactIndex + 1 < static_cast<int>(filteredContacts.size())) {
                    selectedContactIndex++;
                    return true;
                }
            } else if (key == PhoneKey::NAV_UP) {
                if (selectedContactIndex > 0) {
                    selectedContactIndex--;
                    return true;
                }
            } else if (key == PhoneKey::SOFTKEY_RIGHT) {
                if (!contactSearchT9.isEmpty()) {
                    contactSearchT9.backspace();
                    updateFilteredContacts();
                    return true;
                }
                return false; // Exit app via AppManager backstack removal
            } else if (key == PhoneKey::KEY_CALL || key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
                if (!filteredContacts.empty()) {
                    dialNumber(filteredContacts[selectedContactIndex].number);
                    std::cout << "[Calls] Calling contact: " << filteredContacts[selectedContactIndex].name << std::endl;
                    return true;
                }
            }
            break;
        }
    }

    return false;
}

void CallsApp::render(Graphics& gfx) {
    contactSearchT9.tick();
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    if (callState != CallState::IDLE) {
        renderInCall(gfx, appTop, appHeight);
        return;
    }

    // Top Carousel Tab Bar
    renderTabs(gfx, appTop);

    int contentY = appTop + 26;
    int contentH = appHeight - 26;

    switch (activeTab) {
        case CallsTab::DIALER:
            renderDialer(gfx, contentY, contentH);
            break;
        case CallsTab::CALL_LOGS:
            renderCallLogs(gfx, contentY, contentH);
            break;
        case CallsTab::CONTACTS:
            renderContacts(gfx, contentY, contentH);
            break;
    }
}

void CallsApp::renderTabs(Graphics& gfx, int topY) {
    const char* tabs[3] = {"Dialer", "Logs", "Contacts"};
    int tabW = Theme::SCREEN_WIDTH / 3;

    for (int i = 0; i < 3; i++) {
        int tx = i * tabW;
        bool isActive = (static_cast<int>(activeTab) == i);

        uint32_t textColor = isActive ? Theme::COLOR_TEXT_PRIMARY : Theme::COLOR_TEXT_MUTED;
        gfx.drawTextCentered(tx, topY + 6, tabW, tabs[i], textColor, FontSize::SMALL);

        if (isActive) {
            gfx.fillRect(tx + 8, topY + 22, tabW - 16, 2, Theme::COLOR_TEXT_PRIMARY);
        }
    }

    gfx.drawLine(0, topY + 24, Theme::SCREEN_WIDTH, topY + 24, 0x1A1A1A);
}

void CallsApp::renderDialer(Graphics& gfx, int topY, int /*height*/) {
    int boxY = topY + 14;
    gfx.fillRoundedRect(12, boxY, Theme::SCREEN_WIDTH - 24, 52, 6, 0x141414);
    gfx.drawRoundedRect(12, boxY, Theme::SCREEN_WIDTH - 24, 52, 6, 0x2A2A2A);

    if (dialedNumber.empty()) {
        gfx.drawTextCentered(12, boxY + 18, Theme::SCREEN_WIDTH - 24,
                             "Enter number...", Theme::COLOR_TEXT_MUTED, FontSize::MEDIUM);
    } else {
        gfx.drawTextCentered(12, boxY + 14, Theme::SCREEN_WIDTH - 24,
                             dialedNumber, Theme::COLOR_TEXT_PRIMARY, FontSize::LARGE);
    }

    int hintY = topY + 95;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH, "◄  Use Side Arrows to Browse  ►", 0x50DC78, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 24, Theme::SCREEN_WIDTH, "Press Green Call key to dial", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 44, Theme::SCREEN_WIDTH, "Press Right Softkey to delete", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
}

void CallsApp::renderCallLogs(Graphics& gfx, int topY, int /*height*/) {
    int itemY = topY + 6;
    for (size_t i = 0; i < callLogs.size(); i++) {
        const auto& log = callLogs[i];
        bool isSelected = (static_cast<int>(i) == selectedLogIndex);

        uint32_t bg = isSelected ? 0x222222 : 0x121212;
        uint32_t bd = isSelected ? 0xFFFFFF : 0x282828;

        gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 38, 4, bg);
        gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 38, 4, bd, isSelected ? 2 : 1);

        const char* typeSym = "▶";
        uint32_t typeCol = 0x50DC78; // Green outgoing
        if (log.type == LogType::MISSED) {
            typeSym = "✕";
            typeCol = 0xE53935; // Red missed
        } else if (log.type == LogType::INCOMING) {
            typeSym = "◀";
            typeCol = 0x42A5F5; // Blue incoming
        }

        gfx.drawText(18, itemY + 8, typeSym, typeCol, FontSize::SMALL);
        gfx.drawText(30, itemY + 7, log.name, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
        gfx.drawText(Theme::SCREEN_WIDTH - 70, itemY + 8, log.time, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
        gfx.drawText(30, itemY + 22, log.number, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);

        itemY += 44;
    }
}

void CallsApp::renderContacts(Graphics& gfx, int topY, int /*height*/) {
    // 1. Search Bar at Top of Contacts section
    int searchY = topY + 4;
    int searchH = 24;
    gfx.fillRoundedRect(10, searchY, Theme::SCREEN_WIDTH - 20, searchH, 4, 0x141414);
    uint32_t searchBd = contactSearchT9.isEmpty() ? 0x2A2A2A : 0x50DC78;
    gfx.drawRoundedRect(10, searchY, Theme::SCREEN_WIDTH - 20, searchH, 4, searchBd, 1);

    if (contactSearchT9.isEmpty()) {
        gfx.drawText(18, searchY + 6, "Search: Type on keypad...", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    } else {
        std::string searchDisplay = "Search: " + contactSearchT9.getDisplayText(true);
        gfx.drawText(18, searchY + 6, searchDisplay, Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
    }

    // 2. Filtered Contacts List (Scrollable)
    int itemY = searchY + searchH + 6;
    if (filteredContacts.empty()) {
        gfx.drawTextCentered(0, itemY + 30, Theme::SCREEN_WIDTH, "No matching contacts", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
        return;
    }

    int visibleCount = 4;
    int scrollOffset = std::max(0, selectedContactIndex - 1);
    if (scrollOffset + visibleCount > static_cast<int>(filteredContacts.size())) {
        scrollOffset = std::max(0, static_cast<int>(filteredContacts.size()) - visibleCount);
    }

    for (int i = 0; i < visibleCount && (scrollOffset + i) < static_cast<int>(filteredContacts.size()); i++) {
        int idx = scrollOffset + i;
        const auto& c = filteredContacts[idx];
        bool isSelected = (idx == selectedContactIndex);

        uint32_t bg = isSelected ? 0x222222 : 0x121212;
        uint32_t bd = isSelected ? 0xFFFFFF : 0x282828;

        gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 36, 4, bg);
        gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 36, 4, bd, isSelected ? 2 : 1);

        gfx.drawText(20, itemY + 6, c.name, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
        gfx.drawText(20, itemY + 21, c.number, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);

        itemY += 42;
    }
}

void CallsApp::renderInCall(Graphics& gfx, int topY, int /*height*/) {
    uint64_t elapsedSec = (getNowMs() - callStartTimeMs) / 1000;
    if (elapsedSec > 2 && callState == CallState::CALLING) {
        callState = CallState::ACTIVE_CALL;
    }

    std::string statusTitle = (callState == CallState::CALLING) ? "Calling..." : "Call Connected";
    gfx.drawTextCentered(0, topY + 30, Theme::SCREEN_WIDTH, statusTitle, 0x50DC78, FontSize::MEDIUM);

    gfx.drawTextCentered(0, topY + 65, Theme::SCREEN_WIDTH,
                         dialedNumber.empty() ? "+1 555-0199" : dialedNumber,
                         Theme::COLOR_TEXT_PRIMARY, FontSize::LARGE);

    std::ostringstream timerOss;
    timerOss << std::setfill('0') << std::setw(2) << (elapsedSec / 60) << ":"
             << std::setfill('0') << std::setw(2) << (elapsedSec % 60);
    gfx.drawTextCentered(0, topY + 115, Theme::SCREEN_WIDTH,
                         timerOss.str(), Theme::COLOR_TEXT_SECONDARY, FontSize::MEDIUM);

    gfx.drawTextCentered(0, topY + 180, Theme::SCREEN_WIDTH,
                         "Press Red End key to hang up", 0xE53935, FontSize::SMALL);
}
