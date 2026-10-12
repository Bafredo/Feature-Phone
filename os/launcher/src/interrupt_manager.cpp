#include "interrupt_manager.h"
#include "t9_engine.h"
#include "telephony_client.h"
#include "ui.h"
#include <iomanip>
#include <sstream>
namespace {
int priority(InterruptType t) {
    switch (t) {
    case InterruptType::INCOMING_CALL:
        return 100;
    case InterruptType::ACTIVE_CALL:
        return 90;
    case InterruptType::ALARM:
        return 80;
    case InterruptType::FLASH_SMS:
        return 70;
    case InterruptType::SIM_PIN:
        return 60;
    case InterruptType::STK_PROMPT:
        return 50;
    case InterruptType::USSD_DIALOG:
        return 40;
    }
    return 0;
}
class PinView : public InterruptView {
    std::string pin, status;
    bool waiting = false;

  public:
    InterruptType getType() const override {
        return InterruptType::SIM_PIN;
    }
    const char *getLeftSoftkeyLabel() const override {
        return waiting ? "Wait" : "Unlock";
    }
    const char *getRightSoftkeyLabel() const override {
        return pin.empty() ? "Later" : "Clear";
    }
    void result(const phone::Json &e) {
        waiting = false;
        status = e.at("ok").flag() ? "Checking SIM..."
                                   : e.at("error").str("PIN rejected. Check attempts left.");
    }
    bool onKeyEvent(PhoneKey k, bool p) override {
        if (!p || waiting)
            return true;
        if (k >= PhoneKey::NUM_0 && k <= PhoneKey::NUM_9) {
            if (pin.size() < 8)
                pin += char('0' + int(k) - int(PhoneKey::NUM_0));
        } else if (k == PhoneKey::SOFTKEY_RIGHT) {
            if (pin.empty())
                InterruptManager::getInstance().dismissCurrentInterrupt();
            else
                pin.pop_back();
        } else if (k == PhoneKey::KEY_END)
            InterruptManager::getInstance().dismissCurrentInterrupt();
        else if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            if (pin.size() < 4) {
                status = "Enter 4 to 8 digits";
                return true;
            }
            auto req = phone::Json::obj();
            req["action"] = "unlock_sim";
            req["pin"] = pin;
            waiting = TelephonyClient::getInstance().sendAction(req);
            std::fill(pin.begin(), pin.end(), '\0');
            pin.clear();
            status = waiting ? "Unlocking..." : "Modem unavailable";
        }
        return true;
    }
    void render(Graphics &g) override {
        ui::header(g, "SIM locked");
        g.drawTextWrapped(12, 80, 216, 70,
                          "Enter your SIM PIN. Incorrect attempts can lock the SIM.", 0xffffff);
        ui::card(g, 170, true, "PIN", std::string(pin.size(), '*') + "_");
        ui::message(g, status);
    }
};
class CallView : public InterruptView {
    bool active;
    std::string number, name, status;
    int64_t connected;

  public:
    CallView(bool a, std::string n, std::string label, int64_t at = 0)
        : active(a), number(std::move(n)), name(std::move(label)), connected(at) {}
    InterruptType getType() const override {
        return active ? InterruptType::ACTIVE_CALL : InterruptType::INCOMING_CALL;
    }
    const char *getLeftSoftkeyLabel() const override {
        return active ? "" : "Answer";
    }
    const char *getRightSoftkeyLabel() const override {
        return active ? "End" : "Decline";
    }
    bool onKeyEvent(PhoneKey k, bool pressed) override {
        if (!pressed)
            return false;
        if (!active && (k == PhoneKey::KEY_CALL || k == PhoneKey::SOFTKEY_LEFT)) {
            status = TelephonyClient::getInstance().answer() ? "Answering..." : "Modem unavailable";
            return true;
        }
        if (k == PhoneKey::KEY_END || k == PhoneKey::SOFTKEY_RIGHT) {
            status = TelephonyClient::getInstance().hangup() ? "Ending..." : "Modem unavailable";
            return true;
        }
        return true;
    }
    void render(Graphics &g) override {
        ui::header(g, active ? "Call connected" : "Incoming call");
        g.drawIcon(IconType::CALLS, 120, 110, ui::accent);
        g.drawTextEllipsis(12, 155, 216, name.empty() ? number : name, 0xffffff);
        g.drawTextEllipsis(12, 180, 216, number, ui::muted);
        if (active) {
            int64_t seconds = std::max(int64_t(0), (phone::nowMs() - connected) / 1000);
            std::ostringstream timer;
            timer << seconds / 60 << ":" << std::setfill('0') << std::setw(2) << seconds % 60;
            g.drawTextCentered(0, 220, 240, timer.str(), ui::accent);
        }
        ui::message(g, status);
    }
};
class UssdView : public InterruptView {
    std::string message, input, status;
    bool session;
    int scroll = 0;

  public:
    UssdView(std::string s, bool a) : message(std::move(s)), session(a) {}
    InterruptType getType() const override {
        return InterruptType::USSD_DIALOG;
    }
    const char *getLeftSoftkeyLabel() const override {
        return session ? "Reply" : "OK";
    }
    const char *getRightSoftkeyLabel() const override {
        return session ? input.empty() ? "Cancel" : "Clear" : "Dismiss";
    }
    bool onKeyEvent(PhoneKey k, bool pressed) override {
        if (!pressed)
            return false;
        if (k == PhoneKey::SOFTKEY_RIGHT && !input.empty()) {
            input.pop_back();
            return true;
        }
        if (k == PhoneKey::SOFTKEY_RIGHT || k == PhoneKey::KEY_END) {
            if (!session || TelephonyClient::getInstance().cancelUssd())
                InterruptManager::getInstance().dismissCurrentInterrupt();
            else
                status = "Modem unavailable";
            return true;
        }
        if (k == PhoneKey::NAV_DOWN) {
            scroll = std::min(scroll + 1, 100);
            return true;
        }
        if (k == PhoneKey::NAV_UP) {
            scroll = std::max(0, scroll - 1);
            return true;
        }
        if (session && k >= PhoneKey::NUM_0 && k <= PhoneKey::NUM_9) {
            if (input.size() < 32)
                input += char('0' + int(k) - int(PhoneKey::NUM_0));
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            if (!session)
                InterruptManager::getInstance().dismissCurrentInterrupt();
            else if (!input.empty())
                status = TelephonyClient::getInstance().sendUssd(input) ? "Waiting for carrier..."
                                                                        : "Modem unavailable";
            return true;
        }
        return true;
    }
    void render(Graphics &g) override {
        ui::header(g, "Carrier message");
        scroll = g.drawTextWrapped(12, 80, 216, 155, message, 0xffffff, FontSize::MEDIUM, scroll);
        if (session)
            ui::card(g, 235, true, "Response", input + "_");
        ui::message(g, status);
    }
};
class StkView : public InterruptView {
    phone::Json prompt;
    T9Engine text;
    std::string input, status;
    int selected = 0;

  public:
    explicit StkView(phone::Json p) : prompt(std::move(p)) {}
    InterruptType getType() const override {
        return InterruptType::STK_PROMPT;
    }
    const char *getLeftSoftkeyLabel() const override {
        return prompt.at("cmd").str() == "display_text" ? "OK" : "Send";
    }
    const char *getRightSoftkeyLabel() const override {
        return input.empty() && text.isEmpty() ? "Cancel" : "Clear";
    }
    bool onKeyEvent(PhoneKey k, bool pressed) override {
        if (!pressed)
            return false;
        bool menu = prompt.at("cmd").str() == "select_item",
             entry = prompt.at("cmd").str() == "get_input";
        bool numeric = prompt.at("numeric").flag(true);
        if (k == PhoneKey::SOFTKEY_RIGHT && (!input.empty() || !text.isEmpty())) {
            if (numeric)
                input.pop_back();
            else
                text.backspace();
            return true;
        }
        if (menu && k == PhoneKey::NAV_DOWN) {
            selected =
                std::min(std::max(0, int(prompt.at("items").array.size()) - 1), selected + 1);
            return true;
        }
        if (menu && k == PhoneKey::NAV_UP) {
            selected = std::max(0, selected - 1);
            return true;
        }
        if (entry && numeric && k >= PhoneKey::NUM_0 && k <= PhoneKey::NUM_9) {
            if (input.size() < size_t(prompt.at("max").integer()))
                input += char('0' + int(k) - int(PhoneKey::NUM_0));
            return true;
        }
        if (entry && !numeric &&
            text.getDisplayText(false).size() < size_t(prompt.at("max").integer()) &&
            text.handleKey(k))
            return true;
        if (k == PhoneKey::SOFTKEY_RIGHT || k == PhoneKey::KEY_END || k == PhoneKey::SOFTKEY_LEFT ||
            k == PhoneKey::NAV_CENTER) {
            bool cancel = k == PhoneKey::SOFTKEY_RIGHT || k == PhoneKey::KEY_END;
            text.commitPending();
            auto value = numeric ? input : text.getText();
            if (!cancel && entry && value.size() < size_t(prompt.at("min").integer())) {
                status = "Input too short";
                return true;
            }
            auto req = phone::Json::obj();
            req["action"] = "stk_response";
            req["session"] = prompt.at("session");
            req["status"] = cancel ? "cancel" : "ok";
            req["text"] = entry ? value : "";
            if (menu && !prompt.at("items").array.empty())
                req["item"] = prompt.at("items").array[size_t(selected)].at("id");
            status = TelephonyClient::getInstance().sendAction(req) ? "Waiting for SIM..."
                                                                    : "Modem unavailable";
            return true;
        }
        return true;
    }
    void render(Graphics &g) override {
        auto cmd = prompt.at("cmd").str();
        ui::header(g, prompt.at("title").str("SIM services"));
        g.drawTextWrapped(12, 78, 216, 85, prompt.at("text").str(), 0xffffff);
        if (cmd == "get_input") {
            text.tick();
            auto value = prompt.at("numeric").flag(true) ? input : text.getDisplayText(false);
            if (prompt.at("is_pin").flag())
                value = std::string(value.size(), '*');
            ui::card(g, 183, true, "Input", value + "_");
        }
        if (cmd == "select_item") {
            const auto &items = prompt.at("items").array;
            int offset = std::max(0, selected - 2);
            for (int i = offset; i < std::min(int(items.size()), offset + 3); ++i)
                ui::card(g, 106 + (i - offset) * 46, i == selected,
                         items[size_t(i)].at("text").str(), "");
        }
        ui::message(g, status);
    }
};
class NoticeView : public InterruptView {
    std::string title, text;

  public:
    NoticeView(std::string t, std::string m) : title(std::move(t)), text(std::move(m)) {}
    InterruptType getType() const override {
        return InterruptType::FLASH_SMS;
    }
    const char *getLeftSoftkeyLabel() const override {
        return "OK";
    }
    const char *getRightSoftkeyLabel() const override {
        return "Dismiss";
    }
    bool onKeyEvent(PhoneKey k, bool pressed) override {
        if (pressed && (k == PhoneKey::NAV_CENTER || k == PhoneKey::SOFTKEY_LEFT ||
                        k == PhoneKey::SOFTKEY_RIGHT || k == PhoneKey::KEY_END))
            InterruptManager::getInstance().dismissCurrentInterrupt();
        return true;
    }
    void render(Graphics &g) override {
        ui::header(g, title);
        g.drawTextWrapped(12, 85, 216, 190, text, 0xffffff);
    }
};
class AlarmView : public InterruptView {
    std::string title, status;
    std::function<bool(bool)> action;

  public:
    AlarmView(std::string t, std::function<bool(bool)> fn)
        : title(std::move(t)), action(std::move(fn)) {}
    InterruptType getType() const override {
        return InterruptType::ALARM;
    }
    const char *getLeftSoftkeyLabel() const override {
        return "Snooze";
    }
    const char *getRightSoftkeyLabel() const override {
        return "Dismiss";
    }
    bool onKeyEvent(PhoneKey k, bool pressed) override {
        if (!pressed)
            return false;
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER ||
            k == PhoneKey::SOFTKEY_RIGHT || k == PhoneKey::KEY_END) {
            if (action(k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER))
                status = "Saving...";
            else
                status = "Alarm service unavailable";
        }
        return true;
    }
    void render(Graphics &g) override {
        ui::header(g, "Alarm");
        g.drawIcon(IconType::ALARMS, 120, 110, ui::accent);
        g.drawTextWrapped(12, 160, 216, 75, title, 0xffffff);
        g.drawText(12, 240, "Snooze: 5 minutes", ui::muted, FontSize::SMALL);
        ui::message(g, status);
    }
};
} // namespace
InterruptManager &InterruptManager::getInstance() {
    static InterruptManager i;
    return i;
}
void InterruptManager::pushInterrupt(std::shared_ptr<InterruptView> view) {
    auto type = view->getType();
    int64_t expiry = (type == InterruptType::USSD_DIALOG || type == InterruptType::STK_PROMPT)
                         ? phone::nowMs() + 120000
                         : 0;
    pending.erase(std::remove_if(pending.begin(), pending.end(),
                                 [&](const Queued &q) { return q.view->getType() == type; }),
                  pending.end());
    if (!active || active->getType() == type) {
        active = std::move(view);
        expires = expiry;
        return;
    }
    if (priority(type) > priority(active->getType())) {
        if (pending.size() < 8)
            pending.push_front({active, expires});
        active = std::move(view);
        expires = expiry;
    } else if (pending.size() < 8)
        pending.push_back({std::move(view), expiry});
}
void InterruptManager::dismissCurrentInterrupt() {
    if (active && active->getType() == InterruptType::ALARM)
        alarmKey.clear();
    active.reset();
    expires = 0;
    tick();
}
void InterruptManager::dismissType(InterruptType type) {
    pending.erase(std::remove_if(pending.begin(), pending.end(),
                                 [&](const Queued &q) { return q.view->getType() == type; }),
                  pending.end());
    if (active && active->getType() == type)
        dismissCurrentInterrupt();
    if (type == InterruptType::ALARM)
        alarmKey.clear();
    if (type == InterruptType::STK_PROMPT)
        lastStkSession.clear();
}
void InterruptManager::tick() {
    auto now = phone::nowMs();
    pending.erase(std::remove_if(pending.begin(), pending.end(),
                                 [&](const Queued &q) { return q.expires && q.expires <= now; }),
                  pending.end());
    if (active && expires && expires <= now) {
        active.reset();
        expires = 0;
    }
    if (!active && !pending.empty()) {
        auto best =
            std::max_element(pending.begin(), pending.end(), [](const Queued &a, const Queued &b) {
                return priority(a.view->getType()) < priority(b.view->getType());
            });
        active = best->view;
        expires = best->expires;
        pending.erase(best);
    }
}
void InterruptManager::render(Graphics &g) {
    auto current = active;
    if (current)
        current->render(g);
}
bool InterruptManager::dispatchKeyEvent(PhoneKey k, bool p) {
    auto current = active;
    return current ? current->onKeyEvent(k, p) : false;
}
const char *InterruptManager::getLeftSoftkeyLabel() const {
    return active ? active->getLeftSoftkeyLabel() : "Select";
}
const char *InterruptManager::getRightSoftkeyLabel() const {
    return active ? active->getRightSoftkeyLabel() : "Back";
}
void InterruptManager::showIncomingCall(const std::string &n, const std::string &name) {
    pushInterrupt(std::make_shared<CallView>(false, n, name));
}
void InterruptManager::showActiveCall(const std::string &n, int64_t at) {
    dismissType(InterruptType::INCOMING_CALL);
    pushInterrupt(std::make_shared<CallView>(true, n, "", at));
}
void InterruptManager::showUssdDialog(const std::string &s, bool a) {
    pushInterrupt(std::make_shared<UssdView>(s, a));
}
void InterruptManager::showStkPrompt(const std::string &t, const std::string &s, bool p) {
    auto j = phone::Json::obj();
    j["title"] = t;
    j["text"] = s;
    j["is_pin"] = p;
    j["numeric"] = true;
    j["cmd"] = p ? "get_input" : "display_text";
    j["min"] = 4;
    j["max"] = 6;
    pushInterrupt(std::make_shared<StkView>(j));
}
void InterruptManager::showNotice(const std::string &t, const std::string &s) {
    pushInterrupt(std::make_shared<NoticeView>(t, s));
}
void InterruptManager::showSimPin() {
    if (active && active->getType() == InterruptType::SIM_PIN)
        return;
    for (const auto &q : pending)
        if (q.view->getType() == InterruptType::SIM_PIN)
            return;
    pushInterrupt(std::make_shared<PinView>());
}
void InterruptManager::simPinResult(const phone::Json &e) {
    if (auto v = std::dynamic_pointer_cast<PinView>(active))
        v->result(e);
    for (auto &q : pending)
        if (auto v = std::dynamic_pointer_cast<PinView>(q.view))
            v->result(e);
}
void InterruptManager::showAlarm(const std::string &key, const std::string &title,
                                 std::function<bool(bool)> action) {
    if (alarmKey == key)
        return;
    alarmKey = key;
    pushInterrupt(std::make_shared<AlarmView>(title, std::move(action)));
}

void InterruptManager::showStkPrompt(const phone::Json &prompt) {
    if (lastStkSession == prompt.at("session").str() && !lastStkSession.empty())
        return;
    lastStkSession = prompt.at("session").str();
    pushInterrupt(std::make_shared<StkView>(prompt));
}
