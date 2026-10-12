#include "stk_engine.h"
#include "../../../common/sms_codec.h"
#include <sstream>
namespace {
std::vector<std::string> fields(const std::string &text) {
    std::vector<std::string> out;
    std::string value;
    bool quote = false;
    for (char c : text) {
        if (c == '"')
            quote = !quote;
        else if (c == ',' && !quote) {
            out.push_back(value);
            value.clear();
        } else
            value += c;
    }
    out.push_back(value);
    for (auto &s : out) {
        size_t start = s.find_first_not_of(" \t");
        s = start == std::string::npos ? "" : s.substr(start);
        size_t end = s.find_last_not_of(" \t");
        if (end != std::string::npos)
            s.resize(end + 1);
    }
    return out;
}
} // namespace
std::string StkEngine::decodeAlpha(const std::string &text) {
    if (text == "0" || text.empty())
        return "";
    auto bytes = phone::sms::unhex(text);
    if (!bytes.empty() && bytes[0] == 0x80) {
        bytes.erase(bytes.begin());
        return phone::sms::decodeUcs(bytes);
    }
    if (!bytes.empty() && (bytes[0] == 0x81 || bytes[0] == 0x82))
        throw std::runtime_error("compressed SIM alphabet unavailable");
    return phone::sms::decodeGsm(bytes);
}
bool StkEngine::parseProactiveCommand(const std::string &indication, StkPrompt &out) {
    out = {};
    size_t colon = indication.find(':');
    if (colon == std::string::npos)
        return false;
    auto f = fields(indication.substr(colon + 1));
    if (f.empty())
        return false;
    if (f[0] == "2") {
        out.type = StkCommandType::END;
        return true;
    }
    if (f[0] != "0" || f.size() < 2)
        return false;
    auto command = f[1];
    try {
        if ((command == "DISPLAY TEXT" || command == "GET INPUT" || command == "GET INKEY") &&
            f.size() >= 4) {
            size_t used = 0;
            int qualifier = std::stoi(f[2], &used, 16);
            if (used != f[2].size())
                return false;
            out.text = phone::sms::decodeTextString(f[3]);
            if (command == "DISPLAY TEXT")
                out.type = StkCommandType::DISPLAY_TEXT;
            else {
                out.type = StkCommandType::GET_INPUT;
                out.isPin = command == "GET INPUT" && (qualifier & 4);
                out.numeric = !(qualifier & 1);
                if (command == "GET INKEY") {
                    if (qualifier & 4)
                        return false;
                    out.minLength = out.maxLength = 1;
                } else {
                    if (f.size() < 6)
                        return false;
                    out.minLength = std::stoi(f[4]);
                    out.maxLength = std::stoi(f[5]);
                    if (out.minLength < 0 || out.maxLength < out.minLength || out.maxLength > 64)
                        return false;
                }
            }
        } else if ((command == "SET UP MENU" || command == "SELECT ITEM") && f.size() >= 4) {
            out.type = command == "SET UP MENU" ? StkCommandType::SET_UP_MENU
                                                : StkCommandType::SELECT_ITEM;
            out.total = std::stoi(f[2]);
            if (out.total < 0 || out.total > 32)
                return false;
            out.title = decodeAlpha(f[3]);
        } else if (command == "ITEM" && f.size() >= 5) {
            out.type = StkCommandType::ITEM;
            out.itemId = std::stoi(f[3]);
            if (out.itemId < 1 || out.itemId > 255)
                return false;
            out.text = decodeAlpha(f[4]);
        } else
            return false;
        return true;
    } catch (const std::exception &) {
        return false;
    }
}
std::string StkEngine::buildTerminalResponse(int, bool success, const std::string &input) {
    std::string result = "AT+STKTRS=\"" + std::string(success ? "00" : "10") + "\"";
    if (!input.empty()) {
        std::vector<uint8_t> text{8};
        for (auto c : phone::sms::codepoints(input)) {
            if (c > 0xffff)
                throw std::runtime_error("SIM input cannot contain emoji");
            text.push_back(uint8_t(c >> 8));
            text.push_back(uint8_t(c));
        }
        result += ",\"" + phone::sms::hex(text) + "\"";
    }
    return result;
}
