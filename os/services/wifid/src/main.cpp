#include "../../telephonyd/include/ipc_server.h"
#include "wifi_manager.h"
#include <atomic>
#include <condition_variable>
#include <csignal>
#include <deque>
#include <iostream>
static volatile sig_atomic_t quit = 0;
static void signalHandler(int) {
    quit = 1;
}
int main(int argc, char **argv) {
    bool mock = false;
    auto path = phone::socketPath("wifid");
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--mock")
            mock = true;
        else if (a == "--socket" && i + 1 < argc)
            path = argv[++i];
        else
            return 2;
    }
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    WifiManager manager(mock);
    if (!manager.init()) {
        std::cerr << manager.error << '\n';
        return 1;
    }
    IpcServer server(path);
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<std::pair<std::string, int>> queue;
    server.setActionHandler([&](const std::string &text, int fd) {
        std::lock_guard<std::mutex> l(mutex);
        if (queue.size() < 64) {
            queue.emplace_back(text, fd);
            cv.notify_one();
        } else {
            auto e = phone::event("result");
            e["ok"] = false;
            e["error"] = "Service busy";
            server.sendTo(fd, e.dump());
        }
    });
    if (!server.start())
        return 1;
    while (!quit) {
        std::pair<std::string, int> work;
        {
            std::unique_lock<std::mutex> l(mutex);
            cv.wait_for(l, std::chrono::milliseconds(100), [&] { return !queue.empty(); });
            if (queue.empty())
                continue;
            work = queue.front();
            queue.pop_front();
        }
        auto result = phone::event("result");
        result["ok"] = false;
        try {
            auto req = phone::Json::parse(work.first, 16384);
            if (req.type != phone::Json::Object || req.at("version").integer() != 1 ||
                req.at("id").type != phone::Json::String || req.at("id").str().size() > 96)
                throw std::runtime_error("Invalid protocol");
            result["id"] = req.at("id");
            auto action = req.at("action").str();
            result["action"] = action;
            bool ok = true;
            if (action == "get_status") {
                manager.refresh();
            } else if (action == "scan") {
                auto list = phone::Json::list();
                for (const auto &net : manager.scanNetworks()) {
                    auto n = phone::Json::obj();
                    n["ssid"] = net.ssid;
                    n["signal"] = net.signalDbm;
                    n["connected"] = net.connected;
                    list.array.push_back(n);
                }
                result["networks"] = list;
                ok = manager.error.empty();
            } else if (action == "set_mode") {
                auto m = req.at("mode").str();
                if (m != "off" && m != "sta" && m != "ap")
                    throw std::runtime_error("Invalid mode");
                ok = manager.setMode(m == "sta"  ? WifiMode::STATION
                                     : m == "ap" ? WifiMode::AP
                                                 : WifiMode::OFF);
            } else if (action == "connect")
                ok = manager.connectNetwork(req.at("ssid").str(), req.at("psk").str());
            else
                throw std::runtime_error("Unsupported action");
            result["ok"] = ok;
            result["error"] = manager.error;
            result["simulation"] = mock;
            result["mode"] = manager.getMode() == WifiMode::STATION ? "sta"
                             : manager.getMode() == WifiMode::AP    ? "ap"
                                                                    : "off";
            result["ssid"] = manager.getConnectedSsid();
            result["ip"] = manager.getIpAddress();
            result["ap_password"] = manager.getApPassword();
        } catch (const std::exception &e) {
            result["error"] = e.what();
        }
        server.sendTo(work.second, result.dump());
    }
    server.stop();
    return 0;
}
