#include "wifi_app.h"
#include "ui.h"
using phone::Json;
void WifiApp::request(const std::string &action) {
    auto j = Json::obj();
    j["action"] = action;
    if (client.request(j))
        busy = true;
    else
        status = "Request queue full";
}
void WifiApp::onLaunch() {
    active = true;
    request("get_status");
    nextRefresh = phone::nowMs() + 3000;
}
const char *WifiApp::getLeftSoftkeyLabel() const {
    return passwordEntry            ? "Connect"
           : busy                   ? "Working"
           : tab == 1               ? mode == "ap" ? "Stop AP" : "Start AP"
           : networks.array.empty() ? "Scan"
                                    : "Connect";
}
const char *WifiApp::getRightSoftkeyLabel() const {
    return passwordEntry ? password.isEmpty() ? "Cancel" : "Clear" : "Back";
}
void WifiApp::process() {
    for (const auto &e : client.pump()) {
        busy = false;
        simulation = e.at("simulation").flag();
        if (e.at("mode").type == Json::String) {
            mode = e.at("mode").str();
            ssid = e.at("ssid").str();
            ip = e.at("ip").str();
            apPassword = e.at("ap_password").str();
        }
        if (e.at("networks").type == Json::Array) {
            networks = e.at("networks");
            selected = std::clamp(selected, 0, std::max(0, int(networks.array.size()) - 1));
        }
        status = e.at("ok").flag()
                     ? ip.empty() ? mode == "sta" ? "Station ready; connect a network" : "Wi-Fi off"
                                  : "Connected: " + ip
                     : e.at("error").str("Operation failed");
        if (e.at("ok").flag() && e.at("action").str() == "connect") {
            passwordEntry = false;
            password.clear();
            status = ip.empty() ? "Connecting; waiting for address" : "Connected: " + ip;
        }
    }
}
void WifiApp::tick() {
    process();
    if (active && !busy && phone::nowMs() >= nextRefresh) {
        request("get_status");
        nextRefresh = phone::nowMs() + 3000;
    }
}
bool WifiApp::onKeyEvent(PhoneKey k, bool pressed) {
    if (!pressed)
        return false;
    process();
    if (passwordEntry) {
        if (busy)
            return true;
        if (k == PhoneKey::SOFTKEY_RIGHT) {
            if (password.isEmpty())
                passwordEntry = false;
            else
                password.backspace();
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            password.commitPending();
            auto j = Json::obj();
            j["action"] = "connect";
            j["ssid"] = networks.array[size_t(selected)].at("ssid");
            j["psk"] = password.getText();
            busy = client.request(j);
            status = "Connecting...";
            return true;
        }
        if (password.getDisplayText(false).size() < 63 && password.handleKey(k))
            return true;
        return k == PhoneKey::KEY_END ? false : true;
    }
    if (k == PhoneKey::NAV_LEFT || k == PhoneKey::NAV_RIGHT) {
        tab = 1 - tab;
        return true;
    }
    if (k == PhoneKey::NAV_DOWN) {
        selected = std::min(std::max(0, int(networks.array.size()) - 1), selected + 1);
        return true;
    }
    if (k == PhoneKey::NAV_UP) {
        selected = std::max(0, selected - 1);
        return true;
    }
    if (k == PhoneKey::KEY_HASH && !busy) {
        request("scan");
        return true;
    }
    if (k == PhoneKey::NUM_0 && !busy) {
        auto j = Json::obj();
        j["action"] = "set_mode";
        j["mode"] = mode == "off" ? "sta" : "off";
        busy = client.request(j);
        return true;
    }
    if (k == PhoneKey::NAV_CENTER || k == PhoneKey::SOFTKEY_LEFT) {
        if (busy)
            return true;
        if (tab == 1) {
            auto j = Json::obj();
            j["action"] = "set_mode";
            j["mode"] = mode == "ap" ? "off" : "ap";
            busy = client.request(j);
            status = "Switching mode...";
        } else if (networks.array.empty())
            request("scan");
        else {
            password.clear();
            passwordEntry = true;
            status = "Empty password for open network";
        }
        return true;
    }
    return false;
}
void WifiApp::render(Graphics &g) {
    tick();
    password.tick();
    ui::header(g,
               passwordEntry ? "Wi-Fi password"
               : tab == 0    ? "Wi-Fi networks"
                             : "Hotspot",
               simulation ? "Simulation"
               : tab == 0 ? "#: Scan  0: Power  Left/Right: Tab"
                          : "Left/Right: Tab");
    if (passwordEntry) {
        g.drawTextEllipsis(12, 80, 216, networks.array[size_t(selected)].at("ssid").str(),
                           ui::accent);
        ui::card(g, 112, true, "Password",
                 std::string(password.getDisplayText(false).size(), '*') + "_");
        g.drawText(12, 180, std::string("Text mode: ") + password.getModeLabel(), ui::muted,
                   FontSize::SMALL);
    } else if (tab == 0) {
        if (networks.array.empty())
            g.drawTextWrapped(12, 90, 216, 90,
                              "No scan results. Press 0 for station mode, then # to scan.",
                              ui::muted);
        int offset = std::max(0, selected - 3);
        for (int i = offset; i < std::min(int(networks.array.size()), offset + 4); ++i) {
            const auto &n = networks.array[size_t(i)];
            ui::card(g, 76 + (i - offset) * 47, i == selected, n.at("ssid").str(),
                     n.at("ssid").str() == ssid && !ip.empty()
                         ? "Connected"
                         : std::to_string(n.at("signal").integer()) + " dBm");
        }
    } else {
        ui::card(g, 88, false, "FeaturePhone-AP", mode == "ap" ? "Hotspot running" : "Hotspot off");
        if (mode == "ap") {
            g.drawText(12, 151, "Password:", ui::muted, FontSize::SMALL);
            g.drawTextEllipsis(12, 170, 216, apPassword, ui::accent);
            g.drawText(12, 210, "Address: " + ip, ui::muted, FontSize::SMALL);
        }
    }
    ui::message(g, status);
}
