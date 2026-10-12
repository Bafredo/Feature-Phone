#include "calculator_app.h"
#include "graphics.h"
#include "theme.h"
#include <cmath>
#include <iomanip>
#include <sstream>

CalculatorApp::CalculatorApp() = default;

void CalculatorApp::onLaunch() {
    displayStr = "0";
    operand1 = 0.0;
    opChar = 0;
    clearOnNextDigit = true;
    hasError = false;
}

void CalculatorApp::onClose() {
    onLaunch();
}

bool CalculatorApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed)
        return false;

    if (hasError) {
        if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9)
            onLaunch();
        else if (key != PhoneKey::KEY_STAR)
            return false;
    }
    if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
        int d = static_cast<int>(key) - static_cast<int>(PhoneKey::NUM_0);
        if (clearOnNextDigit || displayStr == "0") {
            displayStr = std::to_string(d);
            clearOnNextDigit = false;
        } else if (displayStr.length() < 9) {
            displayStr += std::to_string(d);
        }
        return true;
    }

    if (key == PhoneKey::NAV_UP) { // '+'
        operand1 = std::stod(displayStr);
        opChar = '+';
        clearOnNextDigit = true;
        return true;
    } else if (key == PhoneKey::NAV_DOWN) { // '-'
        operand1 = std::stod(displayStr);
        opChar = '-';
        clearOnNextDigit = true;
        return true;
    } else if (key == PhoneKey::NAV_RIGHT) { // '*'
        operand1 = std::stod(displayStr);
        opChar = '*';
        clearOnNextDigit = true;
        return true;
    } else if (key == PhoneKey::NAV_LEFT) { // '/'
        operand1 = std::stod(displayStr);
        opChar = '/';
        clearOnNextDigit = true;
        return true;
    } else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) { // '='
        if (opChar != 0) {
            double operand2 = std::stod(displayStr);
            double result = 0.0;
            if (opChar == '+')
                result = operand1 + operand2;
            else if (opChar == '-')
                result = operand1 - operand2;
            else if (opChar == '*')
                result = operand1 * operand2;
            else if (opChar == '/') {
                if (operand2 == 0) {
                    displayStr = "Divide by zero";
                    hasError = true;
                    opChar = 0;
                    return true;
                }
                result = operand1 / operand2;
            }
            if (!std::isfinite(result)) {
                displayStr = "Overflow";
                hasError = true;
                opChar = 0;
                return true;
            }

            std::ostringstream oss;
            oss << std::setprecision(9) << result;
            displayStr = oss.str();
            opChar = 0;
            clearOnNextDigit = true;
        }
        return true;
    } else if (key == PhoneKey::KEY_STAR) {
        // Clear
        hasError = false;
        displayStr = "0";
        opChar = 0;
        clearOnNextDigit = true;
        return true;
    }

    return false;
}

void CalculatorApp::render(Graphics &gfx) {
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    // Header
    gfx.drawText(12, appTop + 8, "Calculator", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    if (opChar != 0) {
        std::string opStr = std::string("Op: ") + opChar;
        gfx.drawText(Theme::SCREEN_WIDTH - 50, appTop + 8, opStr, 0x50DC78, FontSize::SMALL);
    }
    gfx.drawLine(0, appTop + 22, Theme::SCREEN_WIDTH, appTop + 22, 0x1A1A1A);

    // Main Calculator LCD display box
    int lcdY = appTop + 36;
    gfx.fillRoundedRect(12, lcdY, Theme::SCREEN_WIDTH - 24, 48, 6, 0x141414);
    gfx.drawRoundedRect(12, lcdY, Theme::SCREEN_WIDTH - 24, 48, 6, 0x333333, 1);

    int textW = gfx.getTextWidth(displayStr, FontSize::MEDIUM);
    gfx.drawText(Theme::SCREEN_WIDTH - 24 - textW, lcdY + 12, displayStr, Theme::COLOR_TEXT_PRIMARY,
                 FontSize::MEDIUM);

    // D-Pad Operator hints
    int hintY = appTop + 105;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH,
                         "D-Pad Operators:", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 20, Theme::SCREEN_WIDTH, "Up: Add (+)",
                         Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 38, Theme::SCREEN_WIDTH, "Down: Subtract (-)",
                         Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 56, Theme::SCREEN_WIDTH, "Right: Multiply (x)",
                         Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 74, Theme::SCREEN_WIDTH, "Left: Divide (/)",
                         Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 98, Theme::SCREEN_WIDTH, "OK / Left Softkey : Equals (=)",
                         0x50DC78, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 116, Theme::SCREEN_WIDTH, "* Key : Clear",
                         Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
}
