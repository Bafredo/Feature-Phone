#pragma once
#include "app.h"
#include <string>

class CalculatorApp : public App {
public:
    CalculatorApp();

    const char* getId() const override { return "calculator"; }
    const char* getTitle() const override { return "Calculator"; }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics& gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char* getLeftSoftkeyLabel() const override { return "="; }
    const char* getRightSoftkeyLabel() const override { return "Back"; }

private:
    std::string displayStr{"0"};
    double operand1{0.0};
    char opChar{0};
    bool clearOnNextDigit{true};
};
