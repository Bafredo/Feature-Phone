#pragma once
#include "graphics.h"
#include <string>

class StatusBar {
  public:
    StatusBar();

    void render(Graphics &gfx);
    void updateClock(const std::string &timeStr);
    void updateBattery(int percentage, bool isCharging);
    void updateCellularSignal(int bars); // 0 to 4
    void updateWifiStatus(bool isConnected, bool isApMode);
    void setCarrierName(const std::string &name);

    const std::string &getClock() const {
        return clockText;
    }

  private:
    std::string carrierName{"No service"};
    std::string clockText{"12:00"};
    int batteryPercentage{-1};
    bool batteryCharging{false};
    int signalBars{0};
    bool wifiConnected{false};
    bool wifiApMode{false};
};
