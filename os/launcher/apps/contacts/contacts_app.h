#pragma once
#include "app.h"
#include "data_store.h"
#include "t9_engine.h"
class ContactsApp : public App {
  public:
    ContactsApp();
    const char *getId() const override {
        return "contacts";
    }
    const char *getTitle() const override {
        return "Contacts";
    }
    void onLaunch() override;
    void onClose() override;
    void render(Graphics &) override;
    bool onKeyEvent(PhoneKey, bool) override;
    const char *getLeftSoftkeyLabel() const override;
    const char *getRightSoftkeyLabel() const override;

  private:
    void reload();
    void filter();
    void beginEdit(bool fresh);
    bool save();
    phone::Json contacts = phone::Json::list();
    std::vector<size_t> filtered;
    int selected = 0;
    T9Engine search, nameInput;
    std::string numberInput, editId, status;
    enum Mode { List, Name, Number, DeleteConfirm } mode = List;
};
