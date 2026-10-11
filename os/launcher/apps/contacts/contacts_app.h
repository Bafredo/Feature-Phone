#pragma once
#include "app.h"
#include "t9_engine.h"
#include <vector>
#include <string>

struct Contact {
    std::string name;
    std::string number;
};

class ContactsApp : public App {
public:
    ContactsApp();

    const char* getId() const override { return "contacts"; }
    const char* getTitle() const override { return "Contacts"; }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics& gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char* getLeftSoftkeyLabel() const override { return "Call"; }
    const char* getRightSoftkeyLabel() const override;

private:
    void updateFilteredContacts();

    std::vector<Contact> contacts;
    std::vector<Contact> filteredContacts;
    int selectedIndex{0};
    T9Engine searchT9;
};
