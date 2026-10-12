#pragma once
#include "../../../common/json.h"
#include <string>
#include <vector>
enum class StkCommandType { DISPLAY_TEXT, GET_INPUT, SELECT_ITEM, SET_UP_MENU, ITEM, END, UNKNOWN };
struct StkPrompt {
    StkCommandType type = StkCommandType::UNKNOWN;
    std::string title = "SIM services", text;
    bool isPin = false, numeric = true;
    int minLength = 0, maxLength = 0, itemId = 0, total = 0;
};
class StkEngine {
  public:
    bool parseProactiveCommand(const std::string &, StkPrompt &);
    std::string buildTerminalResponse(int ignored, bool success, const std::string &input = "");
    static std::string decodeAlpha(const std::string &);
};
