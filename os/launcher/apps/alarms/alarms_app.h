#pragma once
#include "app.h"
#include <string>
#include <vector>

struct AlarmItem {
    int hour;
    int minute;
    std::string label;
    bool enabled;
};

class AlarmsApp : public App {
public:
    AlarmsApp();

    const char* getId() const override { return "alarms"; }
    const char* getTitle() const override { return "Alarms"; }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics& gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char* getLeftSoftkeyLabel() const override { return "Toggle"; }
    const char* getRightSoftkeyLabel() const override { return "Back"; }

private:
    std::vector<AlarmItem> alarms;
    int selectedAlarmIndex{0};
    int timeEditField{0}; // 0 = hour, 1 = minute
};
