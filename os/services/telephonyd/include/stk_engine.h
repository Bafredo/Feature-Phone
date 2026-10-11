#pragma once
#include <string>
#include <vector>

enum class StkCommandType {
    DISPLAY_TEXT,
    GET_INPUT,
    SELECT_ITEM,
    SET_UP_MENU,
    UNKNOWN
};

struct StkPrompt {
    StkCommandType type{StkCommandType::UNKNOWN};
    int commandNumber{1};
    std::string title{"SIM Toolkit"};
    std::string text;
    bool isPin{false};
    int minLength{0};
    int maxLength{16};
    std::vector<std::string> menuItems;
};

class StkEngine {
public:
    StkEngine() = default;

    // Parse proactive command indication from modem (+STKPCI: ...)
    bool parseProactiveCommand(const std::string& indication, StkPrompt& outPrompt);

    // Build terminal response command string (AT+STKTR=...)
    std::string buildTerminalResponse(int commandNumber, bool success, const std::string& inputVal = "");
};
