#pragma once
#include <string>
#include <vector>
#include "app.h"

enum class TextCaseMode {
    TITLE_CASE, // First letter cap, rest lowercase ("Abc")
    UPPER_CASE, // All caps ("ABC")
    LOWER_CASE, // All lowercase ("abc")
    NUMERIC     // Direct digits ("123")
};

class T9Engine {
public:
    T9Engine();

    // Key input handling
    bool handleKey(PhoneKey key);
    void backspace();
    void clear();

    // Time-based commit (call periodically or after timeout)
    void tick();
    void commitPending();

    // Accessors
    const std::string& getText() const { return textBuffer; }
    std::string getDisplayText(bool showCursor = true) const;
    const char* getModeLabel() const;

    void setText(const std::string& str);
    bool isEmpty() const { return textBuffer.empty() && pendingChar == 0; }

private:
    char getCycleChar(int digit, int cycleIndex) const;
    void toggleCaseMode();

    std::string textBuffer;
    char pendingChar{0};
    int lastDigit{-1};
    int cycleCount{0};
    uint64_t lastPressTimeMs{0};

    TextCaseMode caseMode{TextCaseMode::TITLE_CASE};
};
