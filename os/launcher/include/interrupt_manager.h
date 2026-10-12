#pragma once
#include "../../common/json.h"
#include "app.h"
#include "graphics.h"
#include <deque>
#include <functional>
#include <memory>
#include <string>
enum class InterruptType {
    INCOMING_CALL,
    ACTIVE_CALL,
    ALARM,
    FLASH_SMS,
    SIM_PIN,
    STK_PROMPT,
    USSD_DIALOG
};
class InterruptView {
  public:
    virtual ~InterruptView() = default;
    virtual InterruptType getType() const = 0;
    virtual void render(Graphics &) = 0;
    virtual bool onKeyEvent(PhoneKey, bool) = 0;
    virtual const char *getLeftSoftkeyLabel() const = 0;
    virtual const char *getRightSoftkeyLabel() const = 0;
};
class InterruptManager {
  public:
    static InterruptManager &getInstance();
    void pushInterrupt(std::shared_ptr<InterruptView>);
    void dismissCurrentInterrupt();
    void dismissType(InterruptType);
    void tick();
    bool hasActiveInterrupt() const {
        return active != nullptr;
    }
    void render(Graphics &);
    bool dispatchKeyEvent(PhoneKey, bool);
    const char *getLeftSoftkeyLabel() const;
    const char *getRightSoftkeyLabel() const;
    void showIncomingCall(const std::string &, const std::string &name = "");
    void showActiveCall(const std::string &, int64_t connectedAt);
    void showUssdDialog(const std::string &, bool);
    void showStkPrompt(const std::string &, const std::string &, bool);
    void showStkPrompt(const phone::Json &);
    void showNotice(const std::string &, const std::string &);
    void showSimPin();
    void simPinResult(const phone::Json &);
    void showAlarm(const std::string &key, const std::string &title,
                   std::function<bool(bool)> action);

  private:
    struct Queued {
        std::shared_ptr<InterruptView> view;
        int64_t expires;
    };
    std::shared_ptr<InterruptView> active;
    int64_t expires = 0;
    std::deque<Queued> pending;
    std::string alarmKey, lastStkSession;
};
