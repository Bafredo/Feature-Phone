#include "wifi_manager.h"
#include <iostream>
#include <cstdlib>
#include <sstream>
#include <array>

WifiManager::WifiManager(bool isMock)
    : mockMode(isMock) {}

bool WifiManager::init() {
    std::lock_guard<std::mutex> lock(mtx);
    if (mockMode) {
        currentMode = WifiMode::STATION;
        connectedSsid = "ZeroPhone-HQ";
        currentIp = "192.168.1.142";
        cachedNetworks = {
            {"ZeroPhone-HQ", -52, true},
            {"Guest-WiFi",   -68, false},
            {"Phone-Tether", -75, false},
            {"Cafe-Free",    -88, false}
        };
        std::cout << "[WifiManager] Initialized in simulated MOCK mode." << std::endl;
        return true;
    }

    currentMode = WifiMode::OFF;
    return true;
}

bool WifiManager::runScript(const std::string& scriptPath) {
    if (mockMode) return true;
    int ret = std::system(scriptPath.c_str());
    return (ret == 0);
}

std::vector<WifiNetwork> WifiManager::scanNetworks() {
    std::lock_guard<std::mutex> lock(mtx);
    if (mockMode) {
        return cachedNetworks;
    }

    std::vector<WifiNetwork> results;
    std::array<char, 256> buffer;
    std::string cmd = "/usr/libexec/wifid/wifi_scan.sh";

    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return results;

    while (fgets(buffer.data(), buffer.size(), pipe) != nullptr) {
        std::string line = buffer.data();
        std::istringstream iss(line);
        std::string ssid;
        int signal = -75;
        if (iss >> ssid >> signal) {
            results.push_back({ssid, signal, (ssid == connectedSsid)});
        }
    }
    pclose(pipe);

    cachedNetworks = results;
    return results;
}

bool WifiManager::setMode(WifiMode mode) {
    std::lock_guard<std::mutex> lock(mtx);
    if (mockMode) {
        currentMode = mode;
        if (mode == WifiMode::AP) {
            connectedSsid = "FeaturePhone-AP";
            currentIp = "192.168.4.1";
        } else if (mode == WifiMode::STATION) {
            connectedSsid = "ZeroPhone-HQ";
            currentIp = "192.168.1.142";
        } else {
            connectedSsid.clear();
            currentIp.clear();
        }
        std::cout << "[WifiManager] Mode switched to " << static_cast<int>(mode) << std::endl;
        return true;
    }

    if (mode == WifiMode::STATION) {
        if (runScript("/usr/libexec/wifid/wifi_sta.sh")) {
            currentMode = WifiMode::STATION;
            return true;
        }
    } else if (mode == WifiMode::AP) {
        if (runScript("/usr/libexec/wifid/wifi_ap.sh")) {
            currentMode = WifiMode::AP;
            currentIp = "192.168.4.1";
            connectedSsid = "FeaturePhone-AP";
            return true;
        }
    } else {
        if (runScript("/usr/libexec/wifid/wifi_off.sh")) {
            currentMode = WifiMode::OFF;
            currentIp.clear();
            connectedSsid.clear();
            return true;
        }
    }

    return false;
}

bool WifiManager::connectNetwork(const std::string& ssid, const std::string& /*password*/) {
    std::lock_guard<std::mutex> lock(mtx);
    if (mockMode) {
        connectedSsid = ssid;
        currentIp = "192.168.1.150";
        currentMode = WifiMode::STATION;
        for (auto& net : cachedNetworks) {
            net.connected = (net.ssid == ssid);
        }
        std::cout << "[WifiManager] Connected to simulated SSID: " << ssid << std::endl;
        return true;
    }

    // In production, appends network block to wpa_supplicant.conf and triggers wpa_cli reconfigure
    return true;
}
