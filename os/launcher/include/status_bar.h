#pragma once
#include <string>
#include "graphics.h"

class StatusBar {
public:
    StatusBar();

    void render(Graphics& gfx);
    void updateClock(const std::string& timeStr);
    void updateBattery(int percentage, bool isCharging);
    void updateCellularSignal(int bars); // 0 to 4
    void updateWifiStatus(bool isConnected, bool isApMode);
    void setCarrierName(const std::string& name);

    const std::string& getClock() const { return clockText; }

private:
    std::string carrierName{"ZeroPhone OS"};
    std::string clockText{"12:00"};
    int batteryPercentage{85};
    bool batteryCharging{false};
    int signalBars{3};
    bool wifiConnected{true};
    bool wifiApMode{false};
};
