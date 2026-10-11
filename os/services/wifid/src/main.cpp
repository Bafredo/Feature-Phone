#include "wifi_manager.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <unistd.h>
#include <csignal>
#include <iostream>
#include <sstream>
#include <thread>
#include <atomic>
#include <cstring>

static std::atomic<bool> g_shutdown{false};

void sigHandler(int) {
    g_shutdown = true;
}

static std::string extractField(const std::string& json, const std::string& field) {
    std::string key = "\"" + field + "\"";
    size_t kPos = json.find(key);
    if (kPos == std::string::npos) return "";

    size_t colon = json.find(':', kPos + key.length());
    if (colon == std::string::npos) return "";

    size_t start = json.find_first_not_of(" \t", colon + 1);
    if (start == std::string::npos) return "";

    if (json[start] == '"') {
        size_t end = json.find('"', start + 1);
        if (end != std::string::npos) {
            return json.substr(start + 1, end - start - 1);
        }
    } else {
        size_t end = json.find_first_of(",} \t\r\n", start);
        return json.substr(start, end - start);
    }
    return "";
}

int main(int argc, char* argv[]) {
    bool useMock = false;
    std::string sockPath = "/tmp/wifid.sock";

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--mock") {
            useMock = true;
        } else if (arg == "--socket" && i + 1 < argc) {
            sockPath = argv[++i];
        }
    }

    std::signal(SIGINT, sigHandler);
    std::signal(SIGTERM, sigHandler);

    std::cout << "========================================================\n"
              << "  wifid: Wi-Fi Station & AP Hotspot Daemon\n"
              << "========================================================\n";

    WifiManager manager(useMock);
    if (!manager.init()) {
        std::cerr << "[wifid] Initialization failed.\n";
        return 1;
    }

    unlink(sockPath.c_str());
    int serverFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (serverFd < 0) {
        std::cerr << "[wifid] Socket creation error\n";
        return 1;
    }

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, sockPath.c_str(), sizeof(addr.sun_path) - 1);

    if (bind(serverFd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "[wifid] Bind failed\n";
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 5) < 0) {
        std::cerr << "[wifid] Listen failed\n";
        close(serverFd);
        return 1;
    }

    std::cout << "[wifid] Listening on " << sockPath << std::endl;

    while (!g_shutdown) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(serverFd, &fds);
        struct timeval tv{0, 200000}; // 200ms

        int ret = select(serverFd + 1, &fds, nullptr, nullptr, &tv);
        if (ret > 0 && FD_ISSET(serverFd, &fds)) {
            int clientFd = accept(serverFd, nullptr, nullptr);
            if (clientFd >= 0) {
                char buf[512] = {0};
                ssize_t n = read(clientFd, buf, sizeof(buf) - 1);
                if (n > 0) {
                    std::string req(buf);
                    std::string action = extractField(req, "action");
                    std::string resp;

                    if (action == "get_status") {
                        int m = static_cast<int>(manager.getMode());
                        std::string modeStr = (m == 1) ? "sta" : ((m == 2) ? "ap" : "off");
                        std::ostringstream oss;
                        oss << "{\"mode\":\"" << modeStr
                            << "\",\"ssid\":\"" << manager.getConnectedSsid()
                            << "\",\"ip\":\"" << manager.getIpAddress() << "\"}\n";
                        resp = oss.str();
                    } else if (action == "scan") {
                        auto nets = manager.scanNetworks();
                        std::ostringstream oss;
                        oss << "{\"networks\":[";
                        for (size_t i = 0; i < nets.size(); i++) {
                            if (i > 0) oss << ",";
                            oss << "{\"ssid\":\"" << nets[i].ssid
                                << "\",\"signal\":" << nets[i].signalDbm
                                << ",\"connected\":" << (nets[i].connected ? "true" : "false") << "}";
                        }
                        oss << "]}\n";
                        resp = oss.str();
                    } else if (action == "set_mode") {
                        std::string modeVal = extractField(req, "mode");
                        WifiMode target = WifiMode::OFF;
                        if (modeVal == "sta") target = WifiMode::STATION;
                        else if (modeVal == "ap") target = WifiMode::AP;
                        manager.setMode(target);
                        resp = "{\"status\":\"ok\"}\n";
                    } else if (action == "connect") {
                        std::string ssid = extractField(req, "ssid");
                        std::string psk = extractField(req, "psk");
                        manager.connectNetwork(ssid, psk);
                        resp = "{\"status\":\"connected\"}\n";
                    }

                    if (!resp.empty()) {
                        ssize_t w = write(clientFd, resp.c_str(), resp.length());
                        (void)w;
                    }
                }
                close(clientFd);
            }
        }
    }

    close(serverFd);
    unlink(sockPath.c_str());
    std::cout << "[wifid] Daemon shutdown cleanly.\n";
    return 0;
}
