#pragma once
#include "app.h"
#include <string>
#include <vector>

enum class WifiTab {
    STATION_CLIENT = 0,
    HOTSPOT_AP = 1
};

struct UiWifiNetwork {
    std::string ssid;
    int signal;
    bool connected;
};

class WifiApp : public App {
public:
    WifiApp();

    const char* getId() const override { return "wifi"; }
    const char* getTitle() const override { return "Wi-Fi"; }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics& gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char* getLeftSoftkeyLabel() const override;
    const char* getRightSoftkeyLabel() const override { return "Back"; }

private:
    void renderTabs(Graphics& gfx, int topY);
    void renderStationMode(Graphics& gfx, int topY, int height);
    void renderHotspotMode(Graphics& gfx, int topY, int height);

    WifiTab activeTab{WifiTab::STATION_CLIENT};
    bool wifiEnabled{true};
    bool hotspotActive{false};
    int selectedNetworkIdx{0};

    std::vector<UiWifiNetwork> networks;
    std::string connectedIp{"192.168.1.142"};
};
