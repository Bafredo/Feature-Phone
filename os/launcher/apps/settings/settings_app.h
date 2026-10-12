#pragma once
#include "app.h"
#include <string>
#include <vector>

enum class SettingType { SLIDER, TOGGLE, CHOICE, INFO };

struct SettingItem {
    std::string id;
    std::string title;
    SettingType type;
    int value;
    int minValue;
    int maxValue;
    std::vector<std::string> choices;
    std::string infoText;
};

class SettingsApp : public App {
  public:
    SettingsApp();

    const char *getId() const override {
        return "settings";
    }
    const char *getTitle() const override {
        return "Settings";
    }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics &gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char *getLeftSoftkeyLabel() const override;
    const char *getRightSoftkeyLabel() const override {
        return "Back";
    }

    // Setting getters for launcher integration
    int getBrightness() const;
    bool is24HourFormat() const;
    bool isKeypadTonesEnabled() const;
    bool isVibrationEnabled() const;

  private:
    void adjustSetting(int delta);
    void toggleSetting();

    std::string status;
    std::vector<SettingItem> items;
    int selectedIndex{0};
    int scrollOffset{0};
};
