#pragma once
#include "app.h"
#include "data_store.h"
class AlarmsApp : public App {
  public:
    AlarmsApp();
    const char *getId() const override {
        return "alarms";
    }
    const char *getTitle() const override {
        return "Alarms";
    }
    void onLaunch() override;
    void onClose() override {};
    void render(Graphics &) override;
    bool onKeyEvent(PhoneKey, bool) override;
    const char *getLeftSoftkeyLabel() const override {
        return deleting ? "Delete" : alarms.array.empty() ? "New" : "Toggle";
    }
    const char *getRightSoftkeyLabel() const override {
        return deleting ? "Cancel" : "Back";
    }

  private:
    bool save();
    void add();
    phone::Json alarms = phone::Json::list();
    int selected = 0, field = 0;
    bool deleting = false;
    std::string status;
};
