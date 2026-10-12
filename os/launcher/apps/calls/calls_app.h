#pragma once
#include "app.h"
#include "data_store.h"
#include "t9_engine.h"
#include <string>
#include <vector>

enum class CallsTab { DIALER = 0, CALL_LOGS = 1, CONTACTS = 2 };

enum class CallState { IDLE, CALLING, ACTIVE_CALL };

enum class LogType { MISSED, INCOMING, OUTGOING };

struct CallLogEntry {
    std::string name;
    std::string number;
    std::string time;
    LogType type;
};

struct PhoneContact {
    std::string name;
    std::string number;
};

class CallsApp : public App {
  public:
    CallsApp();

    const char *getId() const override {
        return "calls";
    }
    const char *getTitle() const override {
        return "Calls";
    }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics &gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char *getLeftSoftkeyLabel() const override;
    const char *getRightSoftkeyLabel() const override;

    void onServiceEvent(const phone::Json &event);
    void reload();
    void dialNumber(const std::string &num);

  private:
    void updateFilteredContacts();

    void renderTabs(Graphics &gfx, int topY);
    void renderDialer(Graphics &gfx, int topY, int height);
    void renderCallLogs(Graphics &gfx, int topY, int height);
    void renderContacts(Graphics &gfx, int topY, int height);
    void renderInCall(Graphics &gfx, int topY, int height);

    std::string operationStatus;
    CallsTab activeTab{CallsTab::DIALER};
    CallState callState{CallState::IDLE};

    std::string dialedNumber;
    uint64_t callStartTimeMs{0};

    std::vector<CallLogEntry> callLogs;
    int selectedLogIndex{0};

    std::vector<PhoneContact> contacts;
    std::vector<PhoneContact> filteredContacts;
    int selectedContactIndex{0};
    T9Engine contactSearchT9;
};
