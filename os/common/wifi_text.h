#pragma once
#include "json.h"
namespace phone {
inline std::string wifiText(const std::string &input) {
    auto digit = [](char c) {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    std::string result;
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '\\' && i + 1 < input.size()) {
            char c = input[i + 1];
            if (c == 'x' && i + 3 < input.size() && digit(input[i + 2]) >= 0 &&
                digit(input[i + 3]) >= 0) {
                result += char(digit(input[i + 2]) * 16 + digit(input[i + 3]));
                i += 3;
                continue;
            }
            if (c == '\\' || c == '"') {
                result += c;
                ++i;
                continue;
            }
            if (c == 'n' || c == 'r' || c == 't') {
                result += c == 'n' ? '\n' : c == 'r' ? '\r' : '\t';
                ++i;
                continue;
            }
        }
        result += input[i];
    }
    if (!Json::validUtf8(result))
        throw std::runtime_error("SSID alphabet unavailable");
    return result;
}
} // namespace phone
