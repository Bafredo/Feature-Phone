#include "stk_engine.h"
#include <sstream>
#include <iostream>
#include <iomanip>

bool StkEngine::parseProactiveCommand(const std::string& indication, StkPrompt& outPrompt) {
    // Indication format: +STKPCI: <type>,... or +STKPCI: <pdu>
    // For test simulation, we handle parsed strings:
    // +STKPCI: STK_GET_INPUT_PIN,"M-Pesa","Enter M-Pesa PIN:"
    // +STKPCI: STK_DISPLAY_TEXT,"M-Pesa","Confirmed. KES 500 sent."
    // +STKPCI: STK_SELECT_ITEM,"Safaricom","1. M-Pesa|2. M-Shwari|3. My Account"

    size_t colon = indication.find(':');
    if (colon == std::string::npos) return false;

    std::string payload = indication.substr(colon + 1);
    // Trim leading whitespace
    while (!payload.empty() && payload[0] == ' ') payload.erase(0, 1);

    if (payload.find("STK_GET_INPUT_PIN") != std::string::npos || payload.find("GET_INPUT") != std::string::npos) {
        outPrompt.type = StkCommandType::GET_INPUT;
        outPrompt.isPin = true;
        outPrompt.title = "M-Pesa PIN";
        outPrompt.text = "Enter M-Pesa PIN:";
        outPrompt.minLength = 4;
        outPrompt.maxLength = 6;

        // Extract custom quotes if present
        size_t q1 = payload.find('"');
        if (q1 != std::string::npos) {
            size_t q2 = payload.find('"', q1 + 1);
            if (q2 != std::string::npos) {
                outPrompt.title = payload.substr(q1 + 1, q2 - q1 - 1);
                size_t q3 = payload.find('"', q2 + 1);
                if (q3 != std::string::npos) {
                    size_t q4 = payload.find('"', q3 + 1);
                    if (q4 != std::string::npos) {
                        outPrompt.text = payload.substr(q3 + 1, q4 - q3 - 1);
                    }
                }
            }
        }
        return true;
    } else if (payload.find("STK_DISPLAY_TEXT") != std::string::npos || payload.find("DISPLAY_TEXT") != std::string::npos) {
        outPrompt.type = StkCommandType::DISPLAY_TEXT;
        outPrompt.title = "Carrier Alert";
        outPrompt.text = "Transaction completed successfully.";
        size_t q1 = payload.find('"');
        if (q1 != std::string::npos) {
            size_t q2 = payload.find('"', q1 + 1);
            if (q2 != std::string::npos) {
                outPrompt.title = payload.substr(q1 + 1, q2 - q1 - 1);
                size_t q3 = payload.find('"', q2 + 1);
                if (q3 != std::string::npos) {
                    size_t q4 = payload.find('"', q3 + 1);
                    if (q4 != std::string::npos) {
                        outPrompt.text = payload.substr(q3 + 1, q4 - q3 - 1);
                    }
                }
            }
        }
        return true;
    } else if (payload.find("STK_SELECT_ITEM") != std::string::npos || payload.find("SELECT_ITEM") != std::string::npos) {
        outPrompt.type = StkCommandType::SELECT_ITEM;
        outPrompt.title = "SIM Toolkit";
        outPrompt.menuItems = {"1. M-Pesa", "2. M-Shwari", "3. Balance", "4. My Account"};
        return true;
    }

    // Default generic prompt
    outPrompt.type = StkCommandType::DISPLAY_TEXT;
    outPrompt.title = "SIM Toolkit";
    outPrompt.text = payload;
    return true;
}

std::string StkEngine::buildTerminalResponse(int commandNumber, bool success, const std::string& inputVal) {
    // Generates AT+STKTR command
    // Format: AT+STKTR=<cmd_num>,<res_code>[,"<text>"]
    // 0 = Success, 1 = User terminated / back, 2 = Help requested
    std::ostringstream oss;
    oss << "AT+STKTR=" << commandNumber << "," << (success ? "0" : "1");
    if (!inputVal.empty()) {
        oss << ",\"" << inputVal << "\"";
    }
    return oss.str();
}
