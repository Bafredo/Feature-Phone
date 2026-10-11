#pragma once
#include "app.h"
#include <string>
#include <memory>
#include <functional>

enum class InterruptType {
    INCOMING_CALL,   // Full-screen incoming call (Answer/Reject)
    ACTIVE_CALL,     // In-call overlay/minibar
    USSD_DIALOG,     // Carrier USSD balance / menu popup
    STK_DISPLAY_TEXT,// SIM Toolkit message (e.g., M-Pesa transaction summary)
    STK_GET_INPUT,   // SIM Toolkit PIN / text entry prompt
    STK_MENU,        // SIM Toolkit carrier menu (Select Item)
    FLASH_SMS        // Class 0 urgent SMS alert
};

class InterruptView {
public:
    virtual ~InterruptView() = default;
    virtual InterruptType getType() const = 0;
    virtual void onShow(lv_obj_t* parent) = 0;
    virtual void onDismiss() = 0;
    virtual bool onKeyEvent(PhoneKey key, bool isPressed) = 0;
};

class InterruptManager {
public:
    static InterruptManager& getInstance();

    // Trigger high-priority modal overlay over current screen
    void pushInterrupt(std::shared_ptr<InterruptView> interrupt);
    void dismissCurrentInterrupt();
    bool hasActiveInterrupt() const;

    // Direct event dispatch to top interrupt if present
    bool dispatchKeyEvent(PhoneKey key, bool isPressed);

    // Common telephony interrupt triggers
    void showIncomingCall(const std::string& callerNumber, const std::string& callerName = "");
    void showUssdDialog(const std::string& ussdMessage, bool requiresResponse);
    void showStkPrompt(const std::string& title, const std::string& promptText, bool isSecretPinInput);

private:
    InterruptManager() = default;
    std::shared_ptr<InterruptView> activeInterrupt;
};
