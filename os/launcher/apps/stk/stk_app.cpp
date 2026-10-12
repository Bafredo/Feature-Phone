#include "stk_app.h"
#include "telephony_client.h"
#include "ui.h"
void StkApp::onLaunch() {
    auto req = phone::Json::obj();
    req["action"] = "get_stk_menu";
    busy = TelephonyClient::getInstance().sendAction(req);
    status = busy ? "Reading SIM menu..." : "Modem unavailable";
}
void StkApp::onServiceEvent(const phone::Json &e) {
    if (e.at("event").str() == "result" &&
        (e.at("action").str() == "get_stk_menu" || e.at("action").str() == "stk_select")) {
        busy = false;
        if (e.at("items").type == phone::Json::Array) {
            items = e.at("items");
            selected = std::clamp(selected, 0, std::max(0, int(items.array.size()) - 1));
        }
        status = e.at("ok").flag()
                     ? e.at("action").str() == "stk_select" ? "Waiting for SIM..." : ""
                     : e.at("error").str("SIM operation failed");
    }
}
bool StkApp::onKeyEvent(PhoneKey k, bool p) {
    if (!p)
        return false;
    if (k == PhoneKey::NAV_UP) {
        selected = std::max(0, selected - 1);
        return true;
    }
    if (k == PhoneKey::NAV_DOWN) {
        selected = std::min(std::max(0, int(items.array.size()) - 1), selected + 1);
        return true;
    }
    if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
        if (!busy && !items.array.empty()) {
            auto req = phone::Json::obj();
            req["action"] = "stk_select";
            req["item"] = items.array[size_t(selected)].at("id");
            busy = TelephonyClient::getInstance().sendAction(req);
        }
        return true;
    }
    return false;
}
void StkApp::render(Graphics &g) {
    ui::header(g, "SIM services");
    if (items.array.empty())
        g.drawText(12, 100, "No SIM menu available", ui::muted, FontSize::SMALL);
    int offset = std::max(0, selected - 3);
    for (int i = offset; i < std::min(int(items.array.size()), offset + 4); ++i)
        ui::card(g, 78 + (i - offset) * 47, i == selected, items.array[size_t(i)].at("text").str(),
                 "Select to open");
    ui::message(g, status);
}
