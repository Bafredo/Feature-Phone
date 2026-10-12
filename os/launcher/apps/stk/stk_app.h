#pragma once
#include "../../../common/json.h"
#include "app.h"
class StkApp : public App {
  public:
    const char *getId() const override {
        return "stk";
    }
    const char *getTitle() const override {
        return "SIM Apps";
    }
    void onLaunch() override;
    void onClose() override {};
    void render(Graphics &) override;
    bool onKeyEvent(PhoneKey, bool) override;
    const char *getLeftSoftkeyLabel() const override {
        return busy ? "Working" : "Select";
    }
    void onServiceEvent(const phone::Json &);

  private:
    phone::Json items = phone::Json::list();
    int selected = 0;
    bool busy = false;
    std::string status;
};
