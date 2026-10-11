#pragma once
#include "serial_device.h"
#include <string>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <vector>

struct AtResponse {
    bool success{false};
    std::vector<std::string> lines;
    std::string finalStatus; // "OK", "ERROR", "+CME ERROR: ..."
};

using UrcCallback = std::function<void(const std::string& urcLine)>;

class AtChannel {
public:
    explicit AtChannel(std::shared_ptr<ISerialDevice> device);
    ~AtChannel();

    bool start();
    void stop();

    // Synchronous command execution with timeout
    AtResponse sendCommand(const std::string& cmd, int timeoutMs = 3000);

    // Register unsolicited result code listener
    void setUrcCallback(UrcCallback cb) { urcCallback = cb; }

private:
    void readerLoop();
    bool isFinalResponse(const std::string& line, bool& success);

    std::shared_ptr<ISerialDevice> device;
    UrcCallback urcCallback;

    std::thread readerThread;
    std::atomic<bool> running{false};

    std::mutex cmdMutex;
    std::condition_variable cmdCv;
    bool awaitingResponse{false};
    AtResponse currentResponse;
};
