#pragma once
#include "app.h"
#include "t9_engine.h"
#include <vector>
#include <string>

enum class SmsViewMode {
    INBOX,
    THREAD_VIEW,
    COMPOSER
};

struct SmsThread {
    std::string sender;
    std::string number;
    std::string lastMessage;
    std::string time;
    bool isUnread;
};

class SmsApp : public App {
public:
    SmsApp();

    const char* getId() const override { return "sms"; }
    const char* getTitle() const override { return "SMS"; }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics& gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char* getLeftSoftkeyLabel() const override;
    const char* getRightSoftkeyLabel() const override;

private:
    SmsViewMode viewMode{SmsViewMode::INBOX};
    std::vector<SmsThread> threads;
    int selectedThreadIndex{0};

    T9Engine t9;
    std::string recipientNumber{"+1 555-0123"};
};
