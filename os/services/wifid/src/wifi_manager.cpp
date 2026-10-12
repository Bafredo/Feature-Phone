#include "wifi_manager.h"
#include "../../../common/wifi_text.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <sys/file.h>
#include <thread>
using phone::Json;
bool WifiManager::config(const std::string &name, const std::string &content) {
    int lock = open((phone::dataPath() + "/.lock").c_str(),
                    O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (lock < 0 || flock(lock, LOCK_EX) < 0) {
        if (lock >= 0)
            close(lock);
        error = "Wi-Fi data lock unavailable";
        return false;
    }
    struct LockGuard {
        int fd;
        ~LockGuard() {
            flock(fd, LOCK_UN);
            close(fd);
        }
    } guard{lock};
    if (std::filesystem::exists(phone::dataPath() + "/RESTORE_IN_PROGRESS")) {
        error = "Data restore incomplete";
        return false;
    }
    auto path = configDir + "/" + name;
    int fd =
        open((path + ".tmp").c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) {
        error = "Cannot write Wi-Fi configuration";
        return false;
    }
    size_t offset = 0;
    while (offset < content.size()) {
        auto n = write(fd, content.data() + offset, content.size() - offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        offset += size_t(n);
    }
    bool ok = offset == content.size() && fsync(fd) == 0;
    close(fd);
    if (ok)
        ok = rename((path + ".tmp").c_str(), path.c_str()) == 0;
    if (ok) {
        int directory = open(configDir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        ok = directory >= 0 && fsync(directory) == 0;
        if (directory >= 0)
            close(directory);
    }
    if (!ok)
        error = "Cannot commit Wi-Fi configuration";
    return ok;
}
bool WifiManager::init() {
    if (mockMode)
        return true;
    configDir = phone::dataPath() + "/wifi";
    try {
        std::filesystem::create_directories(configDir);
        chmod(configDir.c_str(), 0700);
    } catch (const std::exception &) {
        error = "Wi-Fi data unavailable";
        return false;
    }
    std::ifstream old(configDir + "/ap.key");
    old >> apPassword;
    if (apPassword.size() != 20 ||
        apPassword.find_first_not_of("0123456789abcdef") != std::string::npos) {
        std::ifstream random("/dev/urandom", std::ios::binary);
        unsigned char bytes[10];
        if (!random.read(reinterpret_cast<char *>(bytes), 10)) {
            error = "Random generator unavailable";
            return false;
        }
        std::ostringstream hex;
        for (auto b : bytes)
            hex << std::hex << std::setw(2) << std::setfill('0') << int(b);
        apPassword = hex.str();
        if (!config("ap.key", apPassword + "\n"))
            return false;
    }
    if (!config("hostapd.conf",
                "interface=wlan0\nctrl_interface=/run/"
                "hostapd\ndriver=nl80211\nssid=FeaturePhone-AP\nhw_mode=g\nchannel=6\nwpa=2\nwpa_"
                "key_mgmt=WPA-PSK\nrsn_pairwise=CCMP\nwpa_passphrase=" +
                    apPassword + "\n"))
        return false;
    if (!config("dnsmasq.conf", "interface=wlan0\nbind-interfaces\nport=0\ndhcp-range=192.168.4.10,"
                                "192.168.4.50,255.255.255.0,12h\n"))
        return false;
    refresh();
    return true;
}
bool WifiManager::script(const std::string &name, const std::string &argument) {
    std::vector<std::string> args{phone::env("FEATUREPHONE_WIFI_SCRIPT_DIR", "/usr/libexec/wifid") +
                                  "/" + name};
    if (!argument.empty())
        args.push_back(argument);
    auto r = phone::run(args, 12000);
    if (!r.ok)
        error = r.error;
    return r.ok;
}
void WifiManager::refresh() {
    if (mockMode)
        return;
    connectedSsid.clear();
    currentIp.clear();
    if (!std::filesystem::exists("/sys/class/net/wlan0")) {
        currentMode = WifiMode::OFF;
        error = "Wi-Fi hardware unavailable";
        return;
    }
    // Recover an existing hotspot after a daemon restart from observed state.
    auto hotspot = phone::run({"hostapd_cli", "-i", "wlan0", "status"}, 1000);
    if (hotspot.ok && hotspot.output.find("state=ENABLED") != std::string::npos)
        currentMode = WifiMode::AP;
    if (currentMode != WifiMode::AP) {
        auto state = phone::run({"wpa_cli", "-i", "wlan0", "status"}, 1000);
        std::istringstream lines(state.output);
        std::string l;
        bool completed = false;
        while (std::getline(lines, l)) {
            if (l == "wpa_state=COMPLETED")
                completed = true;
            if (l.rfind("ssid=", 0) == 0)
                try {
                    connectedSsid = phone::wifiText(l.substr(5));
                } catch (const std::exception &e) {
                    error = e.what();
                }
            if (l.rfind("ip_address=", 0) == 0)
                currentIp = l.substr(11);
        }
        if (!completed) {
            connectedSsid.clear();
            currentIp.clear();
        }
        currentMode = state.ok ? WifiMode::STATION : WifiMode::OFF;
    } else {
        std::vector<std::string> statusArguments;
        statusArguments.emplace_back("hostapd_cli");
        statusArguments.emplace_back("-i");
        statusArguments.emplace_back("wlan0");
        statusArguments.emplace_back("status");
        auto alive = phone::run(statusArguments, 1000);
        if (alive.ok && alive.output.find("state=ENABLED") != std::string::npos) {
            connectedSsid = "FeaturePhone-AP";
            std::vector<std::string> ipArguments;
            for (const auto *arg : {"ip", "-4", "-o", "addr", "show", "dev", "wlan0"})
                ipArguments.emplace_back(arg);
            auto ip = phone::run(ipArguments, 1000);
            auto p = ip.output.find("inet ");
            if (p != std::string::npos) {
                p += 5;
                currentIp = ip.output.substr(p, ip.output.find('/', p) - p);
            }
        } else {
            currentMode = WifiMode::OFF;
            error = "Hotspot not running";
        }
    }
}
std::vector<WifiNetwork> WifiManager::scanNetworks() {
    error.clear();
    if (mockMode)
        return {{"Test Network", -52,
                 currentMode == WifiMode::STATION && connectedSsid == "Test Network"},
                {"Guest Wi-Fi", -68, false}};
    if (!std::filesystem::exists("/sys/class/net/wlan0")) {
        error = "Wi-Fi hardware unavailable";
        return {};
    }
    auto scan = phone::run({"wpa_cli", "-i", "wlan0", "scan"}, 1000);
    if (!scan.ok || scan.output.find("OK") == std::string::npos) {
        error = "Start station mode before scanning";
        return {};
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));
    auto results = phone::run({"wpa_cli", "-i", "wlan0", "scan_results"}, 2000);
    if (!results.ok) {
        error = results.error;
        return {};
    }
    return parseScanResults(results.output, connectedSsid);
}
std::vector<WifiNetwork> WifiManager::parseScanResults(const std::string &output,
                                                       const std::string &connectedSsid) {
    std::vector<WifiNetwork> networks;
    std::istringstream lines(output);
    std::string l;
    while (std::getline(lines, l)) {
        std::vector<std::string> f;
        size_t start = 0, pos;
        while ((pos = l.find('\t', start)) != std::string::npos) {
            f.push_back(l.substr(start, pos - start));
            start = pos + 1;
        }
        f.push_back(l.substr(start));
        if (f.size() != 5)
            continue;
        try {
            auto ssid = phone::wifiText(f[4]);
            if (!ssid.empty() && ssid.size() <= 32 && phone::Json::validUtf8(ssid))
                networks.push_back({ssid, std::stoi(f[2]), ssid == connectedSsid});
        } catch (const std::exception &) {
        }
    }
    // Keep a dense radio environment within the 16 KiB response contract.
    std::stable_sort(
        networks.begin(), networks.end(),
        [](const WifiNetwork &a, const WifiNetwork &b) { return a.signalDbm > b.signalDbm; });
    std::vector<WifiNetwork> strongest;
    for (const auto &network : networks) {
        if (std::none_of(strongest.begin(), strongest.end(),
                         [&](const WifiNetwork &saved) { return saved.ssid == network.ssid; }))
            strongest.push_back(network);
        if (strongest.size() == 64)
            break;
    }
    return strongest;
}
bool WifiManager::setMode(WifiMode mode) {
    error.clear();
    if (mockMode) {
        currentMode = mode;
        connectedSsid = mode == WifiMode::AP ? "FeaturePhone-AP" : "";
        currentIp = mode == WifiMode::AP ? "192.168.4.1" : "";
        apPassword = "simulation-only";
        return true;
    }
    bool ok = mode == WifiMode::OFF  ? script("wifi_off.sh")
              : mode == WifiMode::AP ? script("wifi_ap.sh", configDir)
                                     : script("wifi_sta.sh", configDir);
    if (!ok)
        return false;
    currentMode = mode;
    refresh();
    return error.empty();
}
bool WifiManager::connectNetwork(const std::string &ssid, const std::string &password) {
    error.clear();
    if (ssid.empty() || ssid.size() > 32 || ssid.find('\0') != std::string::npos ||
        (!password.empty() && (password.size() < 8 || password.size() > 63))) {
        error = "SSID or password length invalid";
        return false;
    }
    for (unsigned char c : password)
        if (c < 32 || c > 126) {
            error = "Password must use printable ASCII";
            return false;
        }
    if (mockMode) {
        currentMode = WifiMode::STATION;
        connectedSsid = ssid;
        currentIp = "192.168.1.150";
        return true;
    }
    std::ostringstream hex;
    for (unsigned char c : ssid)
        hex << std::hex << std::setw(2) << std::setfill('0') << int(c);
    std::string escaped;
    for (char c : password) {
        if (c == '"' || c == '\\')
            escaped += '\\';
        escaped += c;
    }
    auto block =
        "ctrl_interface=/run/wpa_supplicant\nupdate_config=0\nnetwork={\n ssid=" + hex.str() +
        "\n " + (password.empty() ? std::string("key_mgmt=NONE") : "psk=\"" + escaped + "\"") +
        "\n}\n";
    if (!config("wpa_supplicant.conf", block) || !setMode(WifiMode::STATION))
        return false;
    refresh();
    return true; // Accepted configuration; UI shows connecting until observed COMPLETED + IP.
}
