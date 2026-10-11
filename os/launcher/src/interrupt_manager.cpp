#include "interrupt_manager.h"
#include "telephony_client.h"
#include "app_manager.h"
#include "theme.h"
#include <iostream>

// ========================================================
// 1. Incoming Call Interrupt View
// ========================================================
class IncomingCallView : public InterruptView {
public:
    IncomingCallView(const std::string& number, const std::string& name)
        : number(number), name(name.empty() ? number : name) {}

    InterruptType getType() const override { return InterruptType::INCOMING_CALL; }

    const char* getLeftSoftkeyLabel() const override { return "Answer"; }
    const char* getRightSoftkeyLabel() const override { return "Decline"; }

    bool onKeyEvent(PhoneKey key, bool isPressed) override {
        if (!isPressed) return false;

        if (key == PhoneKey::KEY_CALL || key == PhoneKey::SOFTKEY_LEFT) {
            std::cout << "[IncomingCall] Answering call from " << number << std::endl;
            TelephonyClient::getInstance().answer();
            InterruptManager::getInstance().dismissCurrentInterrupt();
            // Launch Calls app in connected state
            AppManager::getInstance().launchApp("calls");
            return true;
        } else if (key == PhoneKey::KEY_END || key == PhoneKey::SOFTKEY_RIGHT) {
            std::cout << "[IncomingCall] Declining call from " << number << std::endl;
            TelephonyClient::getInstance().hangup();
            InterruptManager::getInstance().dismissCurrentInterrupt();
            return true;
        }
        return false;
    }

    void render(Graphics& gfx) override {
        // Modal Overlay covering the entire viewport
        int appTop = Theme::STATUS_BAR_HEIGHT;
        int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

        gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

        // Center card
        int cardX = 14;
        int cardY = appTop + 30;
        int cardW = Theme::SCREEN_WIDTH - 28;
        int cardH = appHeight - 60;

        gfx.fillRoundedRect(cardX, cardY, cardW, cardH, 8, 0x141414);
        gfx.drawRoundedRect(cardX, cardY, cardW, cardH, 8, 0x50DC78, 2);

        // Header pill
        gfx.fillRoundedRect(cardX + 24, cardY + 16, cardW - 48, 24, 4, 0x1E3A1E);
        gfx.drawRoundedRect(cardX + 24, cardY + 16, cardW - 48, 24, 4, 0x50DC78, 1);
        gfx.drawTextCentered(cardX, cardY + 22, cardW, "INCOMING CALL", 0x50DC78, FontSize::SMALL);

        // Caller Name
        gfx.drawTextCentered(cardX, cardY + 64, cardW, name, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);

        // Caller Number
        if (name != number) {
            gfx.drawTextCentered(cardX, cardY + 96, cardW, number, Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
        }

        // Action instructions
        gfx.drawTextCentered(cardX, cardY + 140, cardW, "Green Call: Answer", 0x50DC78, FontSize::SMALL);
        gfx.drawTextCentered(cardX, cardY + 160, cardW, "Red End: Decline", 0xFF5555, FontSize::SMALL);
    }

private:
    std::string number;
    std::string name;
};

// ========================================================
// 2. USSD Dialog Interrupt View
// ========================================================
class UssdDialogView : public InterruptView {
public:
    UssdDialogView(const std::string& message, bool sessionActive)
        : message(message), sessionActive(sessionActive) {}

    InterruptType getType() const override { return InterruptType::USSD_DIALOG; }

    const char* getLeftSoftkeyLabel() const override {
        return sessionActive ? "Reply" : "OK";
    }
    const char* getRightSoftkeyLabel() const override {
        return sessionActive ? "Cancel" : "Dismiss";
    }

    bool onKeyEvent(PhoneKey key, bool isPressed) override {
        if (!isPressed) return false;

        if (key == PhoneKey::SOFTKEY_RIGHT || key == PhoneKey::KEY_END) {
            InterruptManager::getInstance().dismissCurrentInterrupt();
            return true;
        }

        if (sessionActive) {
            if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
                int digit = static_cast<int>(key) - static_cast<int>(PhoneKey::NUM_0);
                replyText.push_back('0' + digit);
                return true;
            } else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
                if (!replyText.empty()) {
                    TelephonyClient::getInstance().sendUssd(replyText);
                    InterruptManager::getInstance().dismissCurrentInterrupt();
                    return true;
                }
            }
        } else {
            if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
                InterruptManager::getInstance().dismissCurrentInterrupt();
                return true;
            }
        }
        return false;
    }

    void render(Graphics& gfx) override {
        int appTop = Theme::STATUS_BAR_HEIGHT;
        int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

        // Dark modal box
        int cardX = 12;
        int cardY = appTop + 20;
        int cardW = Theme::SCREEN_WIDTH - 24;
        int cardH = appHeight - 40;

        gfx.fillRoundedRect(cardX, cardY, cardW, cardH, 6, 0x141414);
        gfx.drawRoundedRect(cardX, cardY, cardW, cardH, 6, 0xFFFFFF, 2);

        // Title
        gfx.drawText(cardX + 14, cardY + 12, "Carrier USSD", Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
        gfx.drawLine(cardX, cardY + 28, cardX + cardW, cardY + 28, 0x333333);

        // Wrapped message text
        int textY = cardY + 38;
        size_t start = 0;
        while (start < message.size() && textY < cardY + cardH - 50) {
            std::string line = message.substr(start, 26);
            gfx.drawText(cardX + 12, textY, line, Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
            textY += 15;
            start += 26;
        }

        // Reply box if interactive session
        if (sessionActive) {
            int inputY = cardY + cardH - 36;
            gfx.fillRoundedRect(cardX + 10, inputY, cardW - 20, 24, 4, 0x222222);
            gfx.drawRoundedRect(cardX + 10, inputY, cardW - 20, 24, 4, 0x50DC78, 1);
            std::string promptStr = replyText.empty() ? "Enter response..." : replyText + "_";
            gfx.drawText(cardX + 18, inputY + 6, promptStr, Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
        }
    }

private:
    std::string message;
    bool sessionActive;
    std::string replyText;
};

// ========================================================
// 3. STK Prompt Interrupt View (e.g. M-Pesa PIN)
// ========================================================
class StkPromptView : public InterruptView {
public:
    StkPromptView(const std::string& title, const std::string& promptText, bool isPin)
        : title(title), promptText(promptText), isPin(isPin) {}

    InterruptType getType() const override { return InterruptType::STK_PROMPT; }

    const char* getLeftSoftkeyLabel() const override { return "Send"; }
    const char* getRightSoftkeyLabel() const override { return "Cancel"; }

    bool onKeyEvent(PhoneKey key, bool isPressed) override {
        if (!isPressed) return false;

        if (key == PhoneKey::SOFTKEY_RIGHT || key == PhoneKey::KEY_END) {
            TelephonyClient::getInstance().sendStkResponse(false, "");
            InterruptManager::getInstance().dismissCurrentInterrupt();
            return true;
        }

        if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
            int digit = static_cast<int>(key) - static_cast<int>(PhoneKey::NUM_0);
            if (inputText.size() < 8) {
                inputText.push_back('0' + digit);
            }
            return true;
        }

        if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
            if (!inputText.empty()) {
                TelephonyClient::getInstance().sendStkResponse(true, inputText);
                InterruptManager::getInstance().dismissCurrentInterrupt();
                return true;
            }
        }
        return false;
    }

    void render(Graphics& gfx) override {
        int appTop = Theme::STATUS_BAR_HEIGHT;
        int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

        int cardX = 14;
        int cardY = appTop + 24;
        int cardW = Theme::SCREEN_WIDTH - 28;
        int cardH = appHeight - 48;

        gfx.fillRoundedRect(cardX, cardY, cardW, cardH, 6, 0x141414);
        gfx.drawRoundedRect(cardX, cardY, cardW, cardH, 6, 0x50DC78, 2);

        // Header Title
        gfx.fillRoundedRect(cardX + 16, cardY + 12, cardW - 32, 22, 4, 0x2E7D32);
        gfx.drawTextCentered(cardX, cardY + 17, cardW, title, 0xFFFFFF, FontSize::SMALL);

        // Prompt text
        gfx.drawTextCentered(cardX, cardY + 54, cardW, promptText, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);

        // PIN / Input Box
        int boxY = cardY + 90;
        int boxW = cardW - 32;
        gfx.fillRoundedRect(cardX + 16, boxY, boxW, 40, 4, 0x222222);
        gfx.drawRoundedRect(cardX + 16, boxY, boxW, 40, 4, 0x50DC78, 1);

        if (isPin) {
            std::string masked;
            for (size_t i = 0; i < inputText.size(); i++) {
                masked += "* ";
            }
            if (masked.empty()) masked = "- - - -";
            gfx.drawTextCentered(cardX + 16, boxY + 14, boxW, masked, 0x50DC78, FontSize::MEDIUM);
        } else {
            std::string display = inputText.empty() ? "Enter text..." : inputText;
            gfx.drawTextCentered(cardX + 16, boxY + 14, boxW, display, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);
        }

        gfx.drawTextCentered(cardX, cardY + cardH - 32, cardW, "Press Left Softkey to Send", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    }

private:
    std::string title;
    std::string promptText;
    bool isPin;
    std::string inputText;
};

// ========================================================
// InterruptManager Singleton Implementation
// ========================================================
InterruptManager& InterruptManager::getInstance() {
    static InterruptManager instance;
    return instance;
}

void InterruptManager::pushInterrupt(std::shared_ptr<InterruptView> interrupt) {
    activeInterrupt = interrupt;
    std::cout << "[InterruptManager] New interrupt pushed: type="
              << static_cast<int>(interrupt->getType()) << std::endl;
}

void InterruptManager::dismissCurrentInterrupt() {
    if (activeInterrupt) {
        std::cout << "[InterruptManager] Dismissed active interrupt." << std::endl;
        activeInterrupt.reset();
    }
}

void InterruptManager::render(Graphics& gfx) {
    if (activeInterrupt) {
        activeInterrupt->render(gfx);
    }
}

bool InterruptManager::dispatchKeyEvent(PhoneKey key, bool isPressed) {
    if (activeInterrupt) {
        return activeInterrupt->onKeyEvent(key, isPressed);
    }
    return false;
}

const char* InterruptManager::getLeftSoftkeyLabel() const {
    if (activeInterrupt) {
        return activeInterrupt->getLeftSoftkeyLabel();
    }
    return "Select";
}

const char* InterruptManager::getRightSoftkeyLabel() const {
    if (activeInterrupt) {
        return activeInterrupt->getRightSoftkeyLabel();
    }
    return "Back";
}

void InterruptManager::showIncomingCall(const std::string& number, const std::string& name) {
    pushInterrupt(std::make_shared<IncomingCallView>(number, name));
}

void InterruptManager::showUssdDialog(const std::string& message, bool sessionActive) {
    pushInterrupt(std::make_shared<UssdDialogView>(message, sessionActive));
}

void InterruptManager::showStkPrompt(const std::string& title, const std::string& promptText, bool isPin) {
    pushInterrupt(std::make_shared<StkPromptView>(title, promptText, isPin));
}
