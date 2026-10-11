#pragma once
#include <string>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>

struct TelephonyEventHandlers {
    std::function<void(const std::string& number, const std::string& name)> onIncomingCall;
    std::function<void(const std::string& number)> onCallConnected;
    std::function<void(const std::string& reason)> onCallEnded;
    std::function<void(const std::string& sender, const std::string& text, bool flash)> onSmsReceived;
    std::function<void(const std::string& message, bool sessionActive)> onUssdResponse;
    std::function<void(const std::string& cmd, const std::string& title, const std::string& text, bool isPin)> onStkPrompt;
    std::function<void(int bars, int csq, const std::string& carrier)> onSignalUpdate;
};

class TelephonyClient {
public:
    static TelephonyClient& getInstance();

    bool connect(const std::string& socketPath = "/tmp/telephonyd.sock");
    void disconnect();
    bool isConnected() const { return connected; }

    void setHandlers(const TelephonyEventHandlers& handlers) { this->handlers = handlers; }

    // Actions sent to daemon
    bool dial(const std::string& number);
    bool answer();
    bool hangup();
    bool sendSms(const std::string& recipient, const std::string& text);
    bool sendUssd(const std::string& code);
    bool sendStkResponse(bool ok, const std::string& text);

private:
    TelephonyClient();
    ~TelephonyClient();

    void readerLoop();
    bool sendAction(const std::string& json);
    void dispatchEvent(const std::string& eventJson);

    std::string socketPath;
    int clientFd{-1};
    std::atomic<bool> connected{false};
    std::atomic<bool> running{false};
    std::thread readerThread;
    std::mutex sendMutex;

    TelephonyEventHandlers handlers;
};
