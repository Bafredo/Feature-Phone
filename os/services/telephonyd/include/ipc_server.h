#pragma once
#include <string>
#include <vector>
#include <functional>
#include <thread>
#include <mutex>
#include <atomic>

using ActionHandler = std::function<void(const std::string& actionJson, int clientFd)>;

class IpcServer {
public:
    explicit IpcServer(const std::string& socketPath = "/tmp/telephonyd.sock");
    ~IpcServer();

    bool start();
    void stop();

    // Broadcast event string to all connected UI clients
    void broadcastEvent(const std::string& eventJson);

    // Register callback for client action messages
    void setActionHandler(ActionHandler handler) { actionHandler = handler; }

private:
    void acceptLoop();
    void handleClient(int clientFd);
    void removeClient(int clientFd);

    std::string socketPath;
    int serverFd{-1};
    std::atomic<bool> running{false};
    std::thread listenThread;

    std::vector<int> clientFds;
    std::mutex clientsMutex;
    ActionHandler actionHandler;
};
