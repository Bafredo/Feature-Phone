#pragma once
#include "../../../common/store.h"
#include "at_channel.h"
#include "ipc_server.h"
#include "stk_engine.h"
#include <atomic>
#include <condition_variable>
#include <deque>

class TelephonyEngine {
  public:
    TelephonyEngine(std::shared_ptr<AtChannel> at, std::shared_ptr<IpcServer> ipc,
                    bool mock = false);
    ~TelephonyEngine();
    bool init();
    bool start();
    void stop();

  private:
    struct Task {
        std::string text;
        int client = -1;
        bool urc = false;
    };
    void enqueue(Task task);
    void loop();
    void action(const std::string &text, int fd);
    void onUrc(const std::string &line);
    void status();
    void callPoll(bool force = false);
    void readSms(int index);
    bool ingestPdu(const std::string &hex);
    void publish(const phone::Json &event);
    phone::Json snapshot();
    std::shared_ptr<AtChannel> at;
    std::shared_ptr<IpcServer> ipc;
    phone::Store store;
    bool mock = false, stkSupported = false, configured = false, smsConfigured = false,
         ready = false, ussdActive = false, incomingCall = false;
    std::string callState = "idle", number, carrier, simState = "unknown";
    int bars = 0, csq = 99;
    int64_t connectedAt = 0, stkExpires = 0;
    StkEngine stk;
    StkPrompt stkPrompt;
    phone::Json stkItems = phone::Json::list();
    std::string stkSession;
    void publishStk();
    std::atomic<bool> running{false};
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Task> tasks;
    std::thread worker;
    std::atomic<bool> overflow{false};
};
