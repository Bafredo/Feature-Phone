#include "sms_app.h"
#include "graphics.h"
#include "theme.h"
#include <iostream>

SmsApp::SmsApp() {
    threads = {
        {"Alice", "+1 555-0123", "Hey! Are we still meeting?", "11:45", true},
        {"Bob",   "+1 555-0188", "Sounds good, see you at 5.", "09:20", false},
        {"Carrier", "100",       "Your bundle expires in 3 days.", "Yesterday", false}
    };
}

void SmsApp::onLaunch() {
    viewMode = SmsViewMode::INBOX;
    selectedThreadIndex = 0;
}

void SmsApp::onClose() {
    viewMode = SmsViewMode::INBOX;
    t9.clear();
}

const char* SmsApp::getLeftSoftkeyLabel() const {
    if (viewMode == SmsViewMode::INBOX) {
        return "Open";
    } else if (viewMode == SmsViewMode::COMPOSER) {
        return "Send";
    } else {
        return "Reply";
    }
}

const char* SmsApp::getRightSoftkeyLabel() const {
    if (viewMode == SmsViewMode::INBOX) {
        return "Back";
    } else if (viewMode == SmsViewMode::COMPOSER) {
        return t9.isEmpty() ? "Back" : "Clear";
    } else {
        return "Back";
    }
}

bool SmsApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed) return false;

    if (viewMode == SmsViewMode::INBOX) {
        if (key == PhoneKey::NAV_DOWN) {
            if (selectedThreadIndex + 1 < static_cast<int>(threads.size())) {
                selectedThreadIndex++;
                return true;
            }
        } else if (key == PhoneKey::NAV_UP) {
            if (selectedThreadIndex > 0) {
                selectedThreadIndex--;
                return true;
            }
        } else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
            // Open thread
            threads[selectedThreadIndex].isUnread = false; // Mark read
            viewMode = SmsViewMode::THREAD_VIEW;
            return true;
        } else if (key == PhoneKey::NUM_1) {
            // Quick new message shortcut
            viewMode = SmsViewMode::COMPOSER;
            t9.clear();
            return true;
        }
    } else if (viewMode == SmsViewMode::THREAD_VIEW) {
        if (key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
            // Reply
            viewMode = SmsViewMode::COMPOSER;
            recipientNumber = threads[selectedThreadIndex].number;
            t9.clear();
            return true;
        } else if (key == PhoneKey::SOFTKEY_RIGHT) {
            viewMode = SmsViewMode::INBOX;
            return true;
        }
    } else if (viewMode == SmsViewMode::COMPOSER) {
        // T9 keypad input
        if (t9.handleKey(key)) {
            return true;
        }

        if (key == PhoneKey::SOFTKEY_RIGHT) {
            if (!t9.isEmpty()) {
                t9.backspace();
                return true;
            } else {
                viewMode = SmsViewMode::INBOX;
                return true;
            }
        } else if (key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
            // Send SMS
            t9.commitPending();
            std::cout << "[SMS] Sending to " << recipientNumber << ": \"" << t9.getText() << "\"" << std::endl;
            if (!t9.getText().empty()) {
                threads[selectedThreadIndex].lastMessage = "You: " + t9.getText();
                threads[selectedThreadIndex].time = "Just now";
            }
            viewMode = SmsViewMode::INBOX;
            t9.clear();
            return true;
        }
    }

    return false;
}

void SmsApp::render(Graphics& gfx) {
    t9.tick(); // Process 800ms commit timeout
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    if (viewMode == SmsViewMode::INBOX) {
        // Header
        gfx.drawText(12, appTop + 8, "Messages Inbox", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
        gfx.drawText(Theme::SCREEN_WIDTH - 60, appTop + 8, "[1: New]", 0x50DC78, FontSize::SMALL);
        gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

        int itemY = appTop + 30;
        for (size_t i = 0; i < threads.size(); i++) {
            const auto& t = threads[i];
            bool isSelected = (static_cast<int>(i) == selectedThreadIndex);

            // Card
            uint32_t bg = isSelected ? 0x222222 : 0x121212;
            uint32_t bd = isSelected ? 0xFFFFFF : 0x282828;
            gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 48, 5, bg);
            gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 48, 5, bd, isSelected ? 2 : 1);

            // Sender name & time
            gfx.drawText(20, itemY + 8, t.sender, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
            gfx.drawText(Theme::SCREEN_WIDTH - 70, itemY + 8, t.time, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);

            // Message preview
            gfx.drawText(20, itemY + 28, t.lastMessage.substr(0, 24), Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);

            // Unread dot
            if (t.isUnread) {
                gfx.fillCircle(Theme::SCREEN_WIDTH - 25, itemY + 24, 3, 0x50DC78);
            }

            itemY += 56;
        }
    } else if (viewMode == SmsViewMode::THREAD_VIEW) {
        const auto& t = threads[selectedThreadIndex];
        gfx.drawText(12, appTop + 8, t.sender + " (" + t.number + ")", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
        gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

        // Chat bubble
        int bubbleY = appTop + 35;
        gfx.fillRoundedRect(12, bubbleY, Theme::SCREEN_WIDTH - 24, 70, 6, 0x1C1C1C);
        gfx.drawRoundedRect(12, bubbleY, Theme::SCREEN_WIDTH - 24, 70, 6, 0x333333);

        gfx.drawText(20, bubbleY + 12, t.lastMessage, Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
        gfx.drawText(20, bubbleY + 45, t.time, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    } else if (viewMode == SmsViewMode::COMPOSER) {
        // Top: To recipient + T9 mode badge
        gfx.drawText(12, appTop + 8, "To: " + recipientNumber, Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);

        // Mode badge (Abc / ABC / 123) in top right
        std::string modeBadge = std::string("[") + t9.getModeLabel() + "] (*)";
        gfx.drawText(Theme::SCREEN_WIDTH - 65, appTop + 8, modeBadge, 0x50DC78, FontSize::SMALL);
        gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

        // Text composition area
        int compY = appTop + 32;
        gfx.fillRoundedRect(10, compY, Theme::SCREEN_WIDTH - 20, 140, 6, 0x141414);
        gfx.drawRoundedRect(10, compY, Theme::SCREEN_WIDTH - 20, 140, 6, 0xFFFFFF, 1);

        // Text with blinking cursor
        std::string displayText = t9.getDisplayText(true);
        if (displayText == "_") {
            gfx.drawText(18, compY + 12, "Type message using keypad...", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
        } else {
            // Split into lines if needed
            gfx.drawText(18, compY + 12, displayText, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
        }

        // T9 Keypad hints
        gfx.drawTextCentered(0, appTop + 190, Theme::SCREEN_WIDTH,
                             "Press * to toggle Abc/ABC/123", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
        gfx.drawTextCentered(0, appTop + 205, Theme::SCREEN_WIDTH,
                             "Press 0 for space | Right Softkey to delete", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    }
}
