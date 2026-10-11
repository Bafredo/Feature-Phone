#pragma once
#include "at_channel.h"
#include "stk_engine.h"
#include "ipc_server.h"
#include <string>
#include <memory>
#include <thread>
#include <atomic>

enum class CallState {
    IDLE,
    INCOMING_RINGING,
    OUTGOING_DIALING,
    ACTIVE_CALL
};

class TelephonyEngine {
public:
    TelephonyEngine(std::shared_ptr<AtChannel> atChannel,
                    std::shared_ptr<IpcServer> ipcServer);
    ~TelephonyEngine();

    bool init();
    void start();
    void stop();

    // Action handlers (invoked via IPC from UI)
    void handleAction(const std::string& actionJson, int clientFd);

    // Call management
    bool dial(const std::string& number);
    bool answer();
    bool hangup();

    // SMS & USSD
    bool sendSms(const std::string& recipient, const std::string& text);
    bool sendUssd(const std::string& ussdCode);

    // STK Terminal Response
    bool sendStkResponse(bool ok, const std::string& text);

    // State getters
    CallState getCallState() const { return callState; }
    int getSignalBars() const { return signalBars; }
    std::string getCarrierName() const { return carrierName; }

private:
    void onUrc(const std::string& urcLine);
    void pollStatusLoop();
    void updateSignal();

    std::shared_ptr<AtChannel> at;
    std::shared_ptr<IpcServer> ipc;
    StkEngine stk;

    CallState callState{CallState::IDLE};
    std::string currentNumber;
    std::string currentName;
    int signalBars{0};
    int csqRssi{99};
    std::string carrierName{"ZeroNet"};

    std::thread pollerThread;
    std::atomic<bool> running{false};
};
