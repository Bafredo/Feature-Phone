#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

using ActionHandler = std::function<void(const std::string &, int)>;
class IpcServer {
  public:
    explicit IpcServer(const std::string &socketPath);
    ~IpcServer();
    bool start();
    void stop();
    void broadcastEvent(const std::string &eventJson);
    bool sendTo(int fd, const std::string &json);
    void setActionHandler(ActionHandler handler) {
        actionHandler = std::move(handler);
    }

  private:
    void acceptLoop();
    std::string socketPath;
    int serverFd = -1;
    std::atomic<bool> running{false};
    std::thread listenThread;
    std::mutex clientsMutex;
    std::map<int, std::string> clients;
    std::map<int, int64_t> activity;
    std::map<int, int> tokens;
    int nextToken = 1;
    ActionHandler actionHandler;
};
