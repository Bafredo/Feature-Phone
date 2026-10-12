#pragma once
#include "../../../common/process.h"
#include "../../../common/store.h"
#include <vector>
enum class WifiMode { OFF = 0, STATION = 1, AP = 2 };
struct WifiNetwork {
    std::string ssid;
    int signalDbm;
    bool connected;
};
class WifiManager {
  public:
    explicit WifiManager(bool mock) : mockMode(mock) {}
    bool init();
    void refresh();
    WifiMode getMode() const {
        return currentMode;
    }
    std::string getConnectedSsid() const {
        return connectedSsid;
    }
    std::string getIpAddress() const {
        return currentIp;
    }
    std::string getApPassword() const {
        return apPassword;
    }
    std::string error;
    std::vector<WifiNetwork> scanNetworks();
    static std::vector<WifiNetwork> parseScanResults(const std::string &,
                                                     const std::string &connected = "");
    bool setMode(WifiMode mode);
    bool connectNetwork(const std::string &ssid, const std::string &password);

  private:
    bool script(const std::string &name, const std::string &argument = "");
    bool config(const std::string &name, const std::string &content);
    bool mockMode;
    WifiMode currentMode = WifiMode::OFF;
    std::string connectedSsid, currentIp, apPassword, configDir;
};
