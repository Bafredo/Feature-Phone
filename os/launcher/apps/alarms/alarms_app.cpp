#include "alarms_app.h"
#include "ui.h"
#include <iomanip>
#include <sstream>
using phone::Json;
AlarmsApp::AlarmsApp() {
    onLaunch();
}
void AlarmsApp::onLaunch() {
    alarms = phone::data().read("alarms");
    status = phone::data().error;
    selected = std::clamp(selected, 0, std::max(0, int(alarms.array.size()) - 1));
}
bool AlarmsApp::save() {
    bool ok = phone::data().write("alarms", alarms);
    status = ok ? "Saved" : phone::data().error;
    if (!ok)
        onLaunch();
    return ok;
}
void AlarmsApp::add() {
    if (alarms.array.size() >= 16) {
        status = "Maximum 16 alarms";
        return;
    }
    auto a = Json::obj();
    a["id"] = std::to_string(phone::nowMs());
    a["label"] = "Alarm " + std::to_string(alarms.array.size() + 1);
    a["hour"] = 7;
    a["minute"] = 0;
    a["enabled"] = false;
    alarms.array.push_back(a);
    selected = int(alarms.array.size()) - 1;
    save();
}
bool AlarmsApp::onKeyEvent(PhoneKey k, bool pressed) {
    if (!pressed)
        return false;
    if (deleting) {
        if (k == PhoneKey::SOFTKEY_RIGHT) {
            deleting = false;
            return true;
        }
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            alarms.array.erase(alarms.array.begin() + selected);
            selected = std::max(0, selected - 1);
            deleting = false;
            save();
            return true;
        }
        return true;
    }
    if (k == PhoneKey::KEY_HASH) {
        add();
        return true;
    }
    if (alarms.array.empty()) {
        if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
            add();
            return true;
        }
        return false;
    }
    auto &a = alarms.array[size_t(selected)];
    if (k == PhoneKey::SOFTKEY_LEFT || k == PhoneKey::NAV_CENTER) {
        a["enabled"] = !a.at("enabled").flag();
        save();
        return true;
    }
    if (k == PhoneKey::NAV_UP) {
        selected = std::max(0, selected - 1);
        return true;
    }
    if (k == PhoneKey::NAV_DOWN) {
        selected = std::min(int(alarms.array.size()) - 1, selected + 1);
        return true;
    }
    if (k == PhoneKey::KEY_STAR) {
        field = 1 - field;
        return true;
    }
    if (k == PhoneKey::NUM_0) {
        deleting = true;
        return true;
    }
    if (k == PhoneKey::NAV_LEFT || k == PhoneKey::NAV_RIGHT) {
        std::string key = field ? "minute" : "hour";
        int max = field ? 60 : 24;
        int value = int(a.at(key).integer());
        a[key] = (value + (k == PhoneKey::NAV_RIGHT ? 1 : -1) + max) % max;
        save();
        return true;
    }
    return false;
}
void AlarmsApp::render(Graphics &g) {
    ui::header(g, "Alarms",
               deleting ? "Select to delete this alarm"
                        : std::string("#: New  0: Delete  *: ") + (field ? "Minute" : "Hour"));
    if (alarms.array.empty())
        g.drawText(12, 110, "No alarms. Select New.", ui::muted, FontSize::SMALL);
    int offset = std::max(0, selected - 3);
    for (int i = offset; i < std::min(int(alarms.array.size()), offset + 4); ++i) {
        auto a = alarms.array[size_t(i)];
        std::ostringstream time;
        time << std::setfill('0') << std::setw(2) << a.at("hour").integer() << ":" << std::setw(2)
             << a.at("minute").integer();
        ui::card(g, 80 + (i - offset) * 47, i == selected,
                 time.str() + "  " + (a.at("enabled").flag() ? "On" : "Off"), a.at("label").str());
    }
    ui::message(g, status);
}
