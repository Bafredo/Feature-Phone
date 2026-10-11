#pragma once
#include "app.h"
#include "graphics.h"
#include <string>
#include <memory>

enum class InterruptType {
    INCOMING_CALL,
    USSD_DIALOG,
    STK_PROMPT,
    FLASH_SMS
};

class InterruptView {
public:
    virtual ~InterruptView() = default;
    virtual InterruptType getType() const = 0;
    virtual void render(Graphics& gfx) = 0;
    virtual bool onKeyEvent(PhoneKey key, bool isPressed) = 0;
    virtual const char* getLeftSoftkeyLabel() const = 0;
    virtual const char* getRightSoftkeyLabel() const = 0;
};

class InterruptManager {
public:
    static InterruptManager& getInstance();

    void pushInterrupt(std::shared_ptr<InterruptView> interrupt);
    void dismissCurrentInterrupt();
    bool hasActiveInterrupt() const { return activeInterrupt != nullptr; }

    void render(Graphics& gfx);
    bool dispatchKeyEvent(PhoneKey key, bool isPressed);

    const char* getLeftSoftkeyLabel() const;
    const char* getRightSoftkeyLabel() const;

    // Helper interrupt triggers
    void showIncomingCall(const std::string& number, const std::string& name = "");
    void showUssdDialog(const std::string& message, bool sessionActive);
    void showStkPrompt(const std::string& title, const std::string& promptText, bool isPin);

private:
    InterruptManager() = default;
    std::shared_ptr<InterruptView> activeInterrupt;
};
