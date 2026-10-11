#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <atomic>

enum class WifiMode {
    OFF = 0,
    STATION = 1,
    AP = 2
};

struct WifiNetwork {
    std::string ssid;
    int signalDbm{-70};
    bool connected{false};
};

class WifiManager {
public:
    explicit WifiManager(bool isMock = false);
    ~WifiManager() = default;

    bool init();
    WifiMode getMode() const { return currentMode; }
    std::string getIpAddress() const { return currentIp; }
    std::string getConnectedSsid() const { return connectedSsid; }

    std::vector<WifiNetwork> scanNetworks();
    bool setMode(WifiMode mode);
    bool connectNetwork(const std::string& ssid, const std::string& password);

private:
    bool runScript(const std::string& scriptPath);

    bool mockMode{false};
    WifiMode currentMode{WifiMode::OFF};
    std::string currentIp;
    std::string connectedSsid;
    std::vector<WifiNetwork> cachedNetworks;
    mutable std::mutex mtx;
};
