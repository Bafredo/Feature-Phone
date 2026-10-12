#pragma once
#include "app.h"
#include "data_store.h"
#include "t9_engine.h"
class SmsApp : public App {
  public:
    SmsApp();
    const char *getId() const override {
        return "sms";
    }
    const char *getTitle() const override {
        return "SMS";
    }
    void onLaunch() override;
    void onClose() override;
    void render(Graphics &) override;
    bool onKeyEvent(PhoneKey, bool) override;
    const char *getLeftSoftkeyLabel() const override;
    const char *getRightSoftkeyLabel() const override;
    void onServiceEvent(const phone::Json &);
    void reload();
    int unreadCount() const;

  private:
    bool saveDraft();
    void compose(const std::string &recipient = "");
    enum Mode { Inbox, Read, Recipient, Compose } mode = Inbox;
    phone::Json messages = phone::Json::list();
    T9Engine input;
    std::string recipient, status;
    int selected = 0, scroll = 0;
    bool deleting = false, sending = false, uncertain = false, retryArmed = false;
    int64_t lastDraft = 0;
};
