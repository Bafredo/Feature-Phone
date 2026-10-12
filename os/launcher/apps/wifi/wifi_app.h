#pragma once
#include "../../../common/rpc_client.h"
#include "app.h"
#include "t9_engine.h"
class WifiApp : public App {
  public:
    WifiApp() = default;
    const char *getId() const override {
        return "wifi";
    }
    const char *getTitle() const override {
        return "Wi-Fi";
    }
    void onLaunch() override;
    void onClose() override {};
    void render(Graphics &) override;
    bool onKeyEvent(PhoneKey, bool) override;
    const char *getLeftSoftkeyLabel() const override;
    const char *getRightSoftkeyLabel() const override;
    void tick();
    bool connected() const {
        return !ip.empty() && !ssid.empty();
    }
    bool isAp() const {
        return mode == "ap";
    }

  private:
    void request(const std::string &action);
    void process();
    phone::RpcClient client{"wifid"};
    phone::Json networks = phone::Json::list();
    int tab = 0, selected = 0;
    bool busy = false, passwordEntry = false, active = true, simulation = false;
    int64_t nextRefresh = 0;
    T9Engine password;
    std::string mode = "off", ssid, ip, apPassword, status = "Checking service...";
};
