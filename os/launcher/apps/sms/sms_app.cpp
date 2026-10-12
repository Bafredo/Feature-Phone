#include "sms_app.h"
#include "telephony_client.h"
#include "ui.h"
using phone::Json;
SmsApp::SmsApp() {
    reload();
    auto draft = phone::data().read("draft", Json::obj());
    recipient = draft.at("number").str();
    input.setText(draft.at("text").str());
}
void SmsApp::reload() {
    messages = phone::data().read("messages");
    std::reverse(messages.array.begin(), messages.array.end());
    selected = std::clamp(selected, 0, std::max(0, int(messages.array.size()) - 1));
    if (!phone::data().error.empty())
        status = phone::data().error;
}
int SmsApp::unreadCount() const {
    int n = 0;
    for (const auto &m : messages.array)
        if (m.at("unread").flag())
            ++n;
    return n;
}
void SmsApp::onLaunch() {
    reload();
}
void SmsApp::onClose() {
    saveDraft();
}
bool SmsApp::saveDraft() {
    auto draft = Json::obj();
    draft["number"] = recipient;
    draft["text"] = input.getDisplayText(false);
    bool ok = phone::data().write("draft", draft);
    if (!ok)
        status = phone::data().error;
    return ok;
}
void SmsApp::compose(const std::string &n) {
    if (!n.empty())
        recipient = n;
    mode = recipient.empty() ? Recipient : Compose;
    scroll = 0;
    status.clear();
}
const char *SmsApp::getLeftSoftkeyLabel() const {
    return deleting                   ? "Delete"
           : mode == Inbox            ? "New"
           : mode == Read             ? "Reply"
           : mode == Recipient        ? "Next"
           : sending                  ? "Sending"
           : uncertain && !retryArmed ? "Retry?"
                                      : "Send";
}
const char *SmsApp::getRightSoftkeyLabel() const {
    return mode == Compose     ? input.isEmpty() ? "Back" : "Clear"
           : mode == Recipient ? recipient.empty() ? "Back" : "Clear"
                               : "Back";
}
void SmsApp::onServiceEvent(const Json &e) {
    if (e.at("event").str() == "sms_received")
        reload();
    if (e.at("event").str() == "state") {
        reload();
    }
    if (e.at("event").str() == "result" && e.at("action").str() == "send_sms") {
        sending = false;
        if (e.at("ok").flag()) {
            input.clear();
            saveDraft();
            mode = Inbox;
            status = "Message sent";
        } else {
            uncertain = e.at("status").str() == "unknown" || e.at("status").str() == "partial";
            retryArmed = false;
            status = uncertain ? "Delivery uncertain; inspect history"
                               : e.at("error").str("Send failed");
        }
        reload();
    }
}
bool SmsApp::onKeyEvent(PhoneKey k, bool pressed) {
    if (!pressed)
        return false;
    if (deleting) {
        if (k == PhoneKey::SOFTKEY_RIGHT) {
            deleting = false;
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            auto id = messages.array[size_t(selected)].at("id").str();
            if (phone::data().update("messages", [&](Json &list) {
                    list.array.erase(
                        std::remove_if(list.array.begin(), list.array.end(),
                                       [&](const Json &m) { return m.at("id").str() == id; }),
                        list.array.end());
                })) {
                deleting = false;
                mode = Inbox;
                reload();
                status = "Message deleted";
            } else
                status = phone::data().error;
            return true;
        }
        return true;
    }
    if (mode == Inbox) {
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::KEY_HASH) {
            compose();
            return true;
        }
        if (k == PhoneKey::NAV_UP) {
            selected = std::max(0, selected - 1);
            return true;
        }
        if (k == PhoneKey::NAV_DOWN) {
            selected = std::min(std::max(0, int(messages.array.size()) - 1), selected + 1);
            return true;
        }
        if (k == PhoneKey::NAV_CENTER && !messages.array.empty()) {
            auto id = messages.array[size_t(selected)].at("id").str();
            if (!phone::data().update("messages", [&](Json &list) {
                    for (auto &m : list.array)
                        if (m.at("id").str() == id)
                            m["unread"] = false;
                }))
                status = phone::data().error;
            mode = Read;
            scroll = 0;
            reload();
            return true;
        }
    } else if (mode == Read) {
        if (k == PhoneKey::KEY_HASH) {
            deleting = true;
            status = "Delete this message? Select to confirm.";
            return true;
        }
        if (k == PhoneKey::SOFTKEY_RIGHT) {
            mode = Inbox;
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            compose(messages.array[size_t(selected)].at("number").str());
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
    } else if (mode == Recipient) {
        if (k >= PhoneKey::NUM_0 && k <= PhoneKey::NUM_9) {
            if (recipient.size() < 32)
                recipient += char('0' + int(k) - int(PhoneKey::NUM_0));
            saveDraft();
            return true;
        }
        if (k == PhoneKey::KEY_STAR) {
            if (recipient.empty())
                recipient = "+";
            return true;
        }
        if (k == PhoneKey::SOFTKEY_RIGHT) {
            if (!recipient.empty())
                recipient.pop_back();
            else
                mode = Inbox;
            saveDraft();
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            if (phone::validNumber(recipient))
                mode = Compose;
            else
                status = "Enter a valid recipient";
            return true;
        }
    } else if (mode == Compose) {
        if (sending)
            return true;
        if (k == PhoneKey::NAV_LEFT) {
            mode = Recipient;
            return true;
        }
        if (k == PhoneKey::SOFTKEY_RIGHT) {
            if (!input.isEmpty())
                input.backspace();
            else
                mode = Inbox;
            saveDraft();
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            input.commitPending();
            if (input.isEmpty()) {
                status = "Enter a message";
                return true;
            }
            if (uncertain && !retryArmed) {
                retryArmed = true;
                status = "May duplicate SMS. Send again to retry.";
                return true;
            }
            if (saveDraft()) {
                uncertain = false;
                retryArmed = false;
                sending = TelephonyClient::getInstance().sendSms(recipient, input.getText());
                status = sending ? "Submitting..." : "Modem unavailable";
            }
            return true;
        }
        if (input.getDisplayText(false).size() < 480 && input.handleKey(k)) {
            saveDraft();
            return true;
        }
        if (k == PhoneKey::NAV_DOWN) {
            scroll = std::min(scroll + 1, 30);
            return true;
        }
        if (k == PhoneKey::NAV_UP) {
            scroll = std::max(0, scroll - 1);
            return true;
        }
    }
    return false;
}
void SmsApp::render(Graphics &g) {
    input.tick();
    ui::header(g,
               mode == Inbox       ? "Messages"
               : mode == Read      ? "Message"
               : mode == Recipient ? "Recipient"
                                   : "Compose",
               mode == Compose ? "Left: Recipient  *: Text mode" : "");
    if (mode == Inbox) {
        if (messages.array.empty())
            g.drawText(12, 110, "No messages. Select New.", ui::muted, FontSize::SMALL);
        int offset = std::max(0, selected - 3);
        for (int i = offset; i < std::min(int(messages.array.size()), offset + 4); ++i) {
            const auto &m = messages.array[size_t(i)];
            ui::card(g, 76 + (i - offset) * 48, i == selected,
                     (m.at("unread").flag() ? "* " : "") + m.at("number").str(),
                     m.at("status").str() + " | " + m.at("text").str());
        }
    } else if (mode == Read && !messages.array.empty()) {
        const auto &m = messages.array[size_t(selected)];
        g.drawTextEllipsis(12, 78, 216, m.at("number").str(), ui::accent);
        scroll = g.drawTextWrapped(12, 108, 216, 142, m.at("text").str(), 0xffffff,
                                   FontSize::MEDIUM, scroll);
        g.drawTextEllipsis(12, 255, 216,
                           phone::timestamp(m.at("time").integer()) + " " + m.at("status").str(),
                           ui::muted, FontSize::SMALL);
    } else if (mode == Recipient) {
        ui::card(g, 100, true, "To", recipient + "_");
        g.drawText(12, 170, "Press * first for +", ui::muted, FontSize::SMALL);
    } else if (mode == Compose) {
        g.drawTextEllipsis(12, 78, 216, "To: " + recipient, ui::accent);
        g.drawRoundedRect(10, 98, 220, 148, 5, 0xffffff);
        scroll = g.drawTextWrapped(18, 110, 204, 128, input.getDisplayText(true), 0xffffff,
                                   FontSize::MEDIUM, scroll);
        g.drawText(12, 255,
                   std::to_string(input.getDisplayText(false).size()) + "/480  " +
                       input.getModeLabel(),
                   ui::muted, FontSize::SMALL);
    }
    ui::message(g, status);
}
