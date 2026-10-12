#pragma once
#include "../../common/runtime.h"
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <thread>

struct TelephonyEventHandlers {
    std::function<void(const std::string &, const std::string &)> onIncomingCall;
    std::function<void(const std::string &)> onCallConnected, onCallEnded;
    std::function<void(const std::string &, const std::string &, bool)> onSmsReceived;
    std::function<void(const std::string &, bool)> onUssdResponse;
    std::function<void(const std::string &, const std::string &, const std::string &, bool)>
        onStkPrompt;
    std::function<void(int, int, const std::string &)> onSignalUpdate;
    std::function<void(const phone::Json &)> onEvent;
};
class TelephonyClient {
  public:
    static TelephonyClient &getInstance();
    bool connect(const std::string &path = phone::socketPath("telephonyd"));
    void disconnect();
    bool isConnected() const {
        return connected;
    }
    void setHandlers(const TelephonyEventHandlers &h) {
        handlers = h;
    }
    void pump(); // Only the main UI thread dispatches callbacks.
    bool dial(const std::string &number);
    bool answer();
    bool hangup();
    bool sendSms(const std::string &recipient, const std::string &text);
    bool sendUssd(const std::string &code);
    bool cancelUssd();
    bool sendStkResponse(bool ok, const std::string &text);
    bool sendAction(phone::Json request);
    ~TelephonyClient();

  private:
    TelephonyClient() = default;
    void readerLoop();
    void queue(phone::Json event);
    void dispatchEvent(const phone::Json &event);
    TelephonyEventHandlers handlers;
    std::string socketPath, stkSession;
    int fd = -1;
    std::atomic<bool> connected{false}, running{false};
    std::thread reader;
    std::mutex ioMutex, queueMutex;
    std::deque<phone::Json> events;
    struct Pending {
        std::string action;
        int64_t deadline;
    };
    std::map<std::string, Pending> pending;
    std::atomic<unsigned> sequence{0};
};
