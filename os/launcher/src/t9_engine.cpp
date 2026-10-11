#include "t9_engine.h"
#include <chrono>
#include <cctype>

static uint64_t getNowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static const char* KEY_MAPPING[] = {
    " 0",             // 0
    ".,?!'@-_1",      // 1
    "abc2",           // 2
    "def3",           // 3
    "ghi4",           // 4
    "jkl5",           // 5
    "mno6",           // 6
    "pqrs7",          // 7
    "tuv8",           // 8
    "wxyz9"           // 9
};

T9Engine::T9Engine() = default;

void T9Engine::clear() {
    textBuffer.clear();
    pendingChar = 0;
    lastDigit = -1;
    cycleCount = 0;
}

void T9Engine::setText(const std::string& str) {
    clear();
    textBuffer = str;
}

void T9Engine::toggleCaseMode() {
    commitPending();
    switch (caseMode) {
        case TextCaseMode::TITLE_CASE: caseMode = TextCaseMode::UPPER_CASE; break;
        case TextCaseMode::UPPER_CASE: caseMode = TextCaseMode::LOWER_CASE; break;
        case TextCaseMode::LOWER_CASE: caseMode = TextCaseMode::NUMERIC; break;
        case TextCaseMode::NUMERIC:    caseMode = TextCaseMode::TITLE_CASE; break;
    }
}

const char* T9Engine::getModeLabel() const {
    switch (caseMode) {
        case TextCaseMode::TITLE_CASE: return "Abc";
        case TextCaseMode::UPPER_CASE: return "ABC";
        case TextCaseMode::LOWER_CASE: return "abc";
        case TextCaseMode::NUMERIC:    return "123";
    }
    return "Abc";
}

char T9Engine::getCycleChar(int digit, int cycleIndex) const {
    if (digit < 0 || digit > 9) return '?';
    const char* chars = KEY_MAPPING[digit];
    size_t len = 0;
    while (chars[len]) len++;
    if (len == 0) return '?';

    char c = chars[cycleIndex % len];

    // Apply casing
    if (caseMode == TextCaseMode::UPPER_CASE) {
        return std::toupper(c);
    } else if (caseMode == TextCaseMode::TITLE_CASE) {
        bool isStartOfWord = textBuffer.empty() || textBuffer.back() == ' ' || textBuffer.back() == '.';
        return isStartOfWord ? std::toupper(c) : std::tolower(c);
    } else {
        return std::tolower(c);
    }
}

void T9Engine::commitPending() {
    if (pendingChar != 0) {
        textBuffer.push_back(pendingChar);
        pendingChar = 0;
        lastDigit = -1;
        cycleCount = 0;
    }
}

void T9Engine::backspace() {
    if (pendingChar != 0) {
        pendingChar = 0;
        lastDigit = -1;
        cycleCount = 0;
    } else if (!textBuffer.empty()) {
        textBuffer.pop_back();
    }
}

void T9Engine::tick() {
    if (pendingChar != 0) {
        uint64_t now = getNowMs();
        if (now - lastPressTimeMs > 800) { // 800ms commit timeout
            commitPending();
        }
    }
}

bool T9Engine::handleKey(PhoneKey key) {
    if (key == PhoneKey::KEY_STAR) {
        toggleCaseMode();
        return true;
    }

    if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
        int digit = static_cast<int>(key) - static_cast<int>(PhoneKey::NUM_0);
        uint64_t now = getNowMs();

        // Numeric mode enters digits immediately
        if (caseMode == TextCaseMode::NUMERIC) {
            commitPending();
            textBuffer.push_back('0' + digit);
            return true;
        }

        if (digit == lastDigit && (now - lastPressTimeMs < 800)) {
            // Same key pressed rapidly: cycle to next character
            cycleCount++;
            pendingChar = getCycleChar(digit, cycleCount);
        } else {
            // New key pressed: commit previous pending and start new cycle
            commitPending();
            lastDigit = digit;
            cycleCount = 0;
            pendingChar = getCycleChar(digit, 0);
        }

        lastPressTimeMs = now;
        return true;
    }

    return false;
}

std::string T9Engine::getDisplayText(bool showCursor) const {
    std::string out = textBuffer;
    if (pendingChar != 0) {
        out.push_back(pendingChar);
    }
    if (showCursor) {
        out.push_back('_');
    }
    return out;
}
