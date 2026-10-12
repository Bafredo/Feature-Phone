#include "contacts_app.h"
#include "app_manager.h"
#include "calls_app.h"
#include "ui.h"
#include <cctype>
using phone::Json;
static std::string lower(std::string s) {
    for (auto &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
ContactsApp::ContactsApp() {
    reload();
}
void ContactsApp::reload() {
    contacts = phone::data().read("contacts");
    status = phone::data().error;
    filter();
}
void ContactsApp::filter() {
    auto query = lower(search.getDisplayText(false));
    filtered.clear();
    for (size_t i = 0; i < contacts.array.size(); ++i)
        if (lower(contacts.array[i].at("name").str()).find(query) != std::string::npos ||
            contacts.array[i].at("number").str().find(query) != std::string::npos)
            filtered.push_back(i);
    selected = std::clamp(selected, 0, std::max(0, int(filtered.size()) - 1));
}
void ContactsApp::onLaunch() {
    reload();
}
void ContactsApp::onClose() {}
const char *ContactsApp::getLeftSoftkeyLabel() const {
    return mode == Name            ? "Next"
           : mode == Number        ? "Save"
           : mode == DeleteConfirm ? "Delete"
           : filtered.empty()      ? "New"
                                   : "Call";
}
const char *ContactsApp::getRightSoftkeyLabel() const {
    return mode == Name            ? nameInput.isEmpty() ? "Cancel" : "Clear"
           : mode == Number        ? numberInput.empty() ? "Back" : "Clear"
           : mode == DeleteConfirm ? "Cancel"
           : search.isEmpty()      ? "Back"
                                   : "Clear";
}
void ContactsApp::beginEdit(bool fresh) {
    editId = "";
    nameInput.clear();
    numberInput.clear();
    if (!fresh && !filtered.empty()) {
        auto c = contacts.array[filtered[size_t(selected)]];
        editId = c.at("id").str();
        nameInput.setText(c.at("name").str());
        numberInput = c.at("number").str();
    }
    mode = Name;
    status.clear();
}
bool ContactsApp::save() {
    nameInput.commitPending();
    if (nameInput.isEmpty() || nameInput.getText().size() > 64 ||
        !phone::validNumber(numberInput)) {
        status = "Enter name and valid number";
        return false;
    }
    auto c = Json::obj();
    c["id"] = editId.empty()
                  ? std::to_string(std::time(nullptr)) + ":" + std::to_string(phone::nowMs())
                  : editId;
    c["name"] = nameInput.getText();
    c["number"] = numberInput;
    bool ok = phone::data().update("contacts", [&](Json &list) {
        if (list.array.size() >= 1000 && editId.empty())
            throw std::runtime_error("Contact limit reached");
        for (auto &old : list.array)
            if (old.at("id").str() == editId && !editId.empty()) {
                old = c;
                return;
            }
        list.array.push_back(c);
    });
    if (ok) {
        mode = List;
        reload();
        status = "Contact saved";
    } else
        status = phone::data().error;
    return ok;
}
bool ContactsApp::onKeyEvent(PhoneKey key, bool pressed) {
    if (!pressed)
        return false;
    if (mode == Name) {
        if (nameInput.getDisplayText(false).size() < 64 && nameInput.handleKey(key))
            return true;
        if (key == PhoneKey::SOFTKEY_RIGHT) {
            if (!nameInput.isEmpty())
                nameInput.backspace();
            else
                mode = List;
            return true;
        }
        if (key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
            nameInput.commitPending();
            mode = Number;
            return true;
        }
        return key == PhoneKey::KEY_END ? false : true;
    }
    if (mode == Number) {
        if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
            if (numberInput.size() < 32)
                numberInput += char('0' + int(key) - int(PhoneKey::NUM_0));
            return true;
        }
        if (key == PhoneKey::KEY_STAR) {
            if (numberInput.empty())
                numberInput = "+";
            return true;
        }
        if (key == PhoneKey::SOFTKEY_RIGHT) {
            if (numberInput.empty())
                mode = Name;
            else
                numberInput.pop_back();
            return true;
        }
        if (key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
            save();
            return true;
        }
        return key == PhoneKey::KEY_END ? false : true;
    }
    if (mode == DeleteConfirm) {
        if (key == PhoneKey::SOFTKEY_RIGHT) {
            mode = List;
            return true;
        }
        if (key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::NAV_CENTER) {
            auto id = contacts.array[filtered[size_t(selected)]].at("id").str();
            if (phone::data().update("contacts", [&](Json &list) {
                    list.array.erase(
                        std::remove_if(list.array.begin(), list.array.end(),
                                       [&](const Json &c) { return c.at("id").str() == id; }),
                        list.array.end());
                })) {
                mode = List;
                reload();
            } else
                status = phone::data().error;
            return true;
        }
        return true;
    }
    if (key == PhoneKey::KEY_HASH) {
        beginEdit(true);
        return true;
    }
    if (key == PhoneKey::NAV_RIGHT && !filtered.empty()) {
        beginEdit(false);
        return true;
    }
    if (key == PhoneKey::NAV_LEFT && !filtered.empty()) {
        mode = DeleteConfirm;
        return true;
    }
    if (search.handleKey(key)) {
        filter();
        return true;
    }
    if (key == PhoneKey::SOFTKEY_RIGHT && !search.isEmpty()) {
        search.backspace();
        filter();
        return true;
    }
    if (key == PhoneKey::NAV_UP) {
        selected = std::max(0, selected - 1);
        return true;
    }
    if (key == PhoneKey::NAV_DOWN) {
        selected = std::min(std::max(0, int(filtered.size()) - 1), selected + 1);
        return true;
    }
    if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT || key == PhoneKey::KEY_CALL) {
        if (filtered.empty()) {
            beginEdit(true);
            return true;
        }
        auto c = contacts.array[filtered[size_t(selected)]];
        auto calls = std::dynamic_pointer_cast<CallsApp>(AppManager::getInstance().getApp("calls"));
        if (calls) {
            AppManager::getInstance().launchApp("calls");
            calls->dialNumber(c.at("number").str());
        }
        return true;
    }
    return false;
}
void ContactsApp::render(Graphics &g) {
    search.tick();
    nameInput.tick();
    filter();
    ui::header(g,
               mode == List            ? "Contacts"
               : mode == DeleteConfirm ? "Delete contact?"
                                       : "Edit contact",
               mode == List ? "#: New  Right: Edit  Left: Delete" : "");
    if (mode == List) {
        g.drawTextEllipsis(12, 70, 216, "Search: " + search.getDisplayText(false), ui::muted,
                           FontSize::SMALL);
        if (filtered.empty())
            g.drawText(12, 112, "No contacts. Press # to add.", ui::muted, FontSize::SMALL);
        int offset = std::max(0, selected - 3);
        for (int i = offset; i < std::min(int(filtered.size()), offset + 4); ++i) {
            auto c = contacts.array[filtered[size_t(i)]];
            ui::card(g, 90 + (i - offset) * 46, i == selected, c.at("name").str(),
                     c.at("number").str());
        }
    } else if (mode == DeleteConfirm) {
        g.drawTextWrapped(12, 95, 216, 90,
                          "Delete " + contacts.array[filtered[size_t(selected)]].at("name").str() +
                              "? This removes the saved contact.",
                          0xffffff);
    } else {
        ui::card(g, 90, mode == Name, "Name", nameInput.getDisplayText(false));
        ui::card(g, 140, mode == Number, "Number", numberInput);
        g.drawText(12, 205, "Press * first for +", ui::muted, FontSize::SMALL);
    }
    ui::message(g, status);
}
