#pragma once
#include "serial_device.h"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
struct AtResponse {
    bool success = false;
    std::vector<std::string> lines;
    std::string finalStatus;
};
using UrcCallback = std::function<void(const std::string &)>;
class AtChannel {
  public:
    explicit AtChannel(std::shared_ptr<ISerialDevice> device);
    ~AtChannel();
    bool start();
    void stop();
    bool healthy() {
        std::lock_guard<std::mutex> lock(responseMutex);
        return running && !poisoned;
    }
    AtResponse sendCommand(const std::string &cmd, int timeoutMs = 3000);
    AtResponse sendPdu(const std::string &hex, int length, int timeoutMs = 30000);
    AtResponse sendSms(const std::string &recipient, const std::string &body,
                       int timeoutMs = 30000);
    void setUrcCallback(UrcCallback cb) {
        urcCallback = std::move(cb);
    }

  private:
    AtResponse transact(const std::string &bytes, int timeoutMs, bool prompt = false);
    void readerLoop();
    std::shared_ptr<ISerialDevice> device;
    UrcCallback urcCallback;
    std::thread readerThread;
    std::atomic<bool> running{false};
    std::mutex transactionMutex, responseMutex;
    std::condition_variable responseCv;
    bool awaiting = false, wantPrompt = false;
    std::string expectedPrefix;
    AtResponse response;
    bool poisoned = false;
};
