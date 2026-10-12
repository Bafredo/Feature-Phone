#pragma once
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

// Protocol JSON is deliberately integer-only. Size/depth limits apply to both
// IPC and persisted records; malformed input never reaches an action handler.
namespace phone {
struct Json {
    enum Type { Null, Boolean, Number, String, Array, Object } type = Null;
    bool boolean = false;
    int64_t number = 0;
    std::string string;
    std::vector<Json> array;
    std::map<std::string, Json> object;
    Json() = default;
    Json(bool v) : type(Boolean), boolean(v) {}
    Json(int v) : type(Number), number(v) {}
    Json(int64_t v) : type(Number), number(v) {}
    Json(const char *v) : type(String), string(v) {}
    Json(std::string v) : type(String), string(std::move(v)) {}
    static Json obj() {
        Json v;
        v.type = Object;
        return v;
    }
    static Json list() {
        Json v;
        v.type = Array;
        return v;
    }
    Json &operator[](const std::string &key) {
        if (type != Object)
            throw std::runtime_error("expected object");
        return object[key];
    }
    const Json &at(const std::string &key) const {
        static const Json empty;
        auto i = object.find(key);
        return i == object.end() ? empty : i->second;
    }
    std::string str(const std::string &fallback = "") const {
        return type == String ? string : fallback;
    }
    int64_t integer(int64_t fallback = 0) const {
        return type == Number ? number : fallback;
    }
    bool flag(bool fallback = false) const {
        return type == Boolean ? boolean : fallback;
    }
    static void utf8(std::string &out, uint32_t c) {
        if (c < 0x80)
            out += char(c);
        else if (c < 0x800) {
            out += char(0xc0 | (c >> 6));
            out += char(0x80 | (c & 63));
        } else if (c < 0x10000) {
            out += char(0xe0 | (c >> 12));
            out += char(0x80 | ((c >> 6) & 63));
            out += char(0x80 | (c & 63));
        } else {
            out += char(0xf0 | (c >> 18));
            out += char(0x80 | ((c >> 12) & 63));
            out += char(0x80 | ((c >> 6) & 63));
            out += char(0x80 | (c & 63));
        }
    }
    static bool validUtf8(const std::string &s) {
        for (size_t i = 0; i < s.size();) {
            uint32_t c = static_cast<unsigned char>(s[i++]);
            if (c < 128)
                continue;
            int n;
            uint32_t min;
            if (c >= 0xc2 && c <= 0xdf) {
                n = 1;
                min = 0x80;
                c &= 31;
            } else if (c >= 0xe0 && c <= 0xef) {
                n = 2;
                min = 0x800;
                c &= 15;
            } else if (c >= 0xf0 && c <= 0xf4) {
                n = 3;
                min = 0x10000;
                c &= 7;
            } else
                return false;
            while (n--) {
                if (i == s.size())
                    return false;
                auto b = static_cast<unsigned char>(s[i++]);
                if ((b & 0xc0) != 0x80)
                    return false;
                c = (c << 6) | (b & 63);
            }
            if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
                return false;
        }
        return true;
    }
    static std::string quote(const std::string &s) {
        if (!validUtf8(s))
            throw std::runtime_error("invalid UTF-8");
        std::string out = "\"";
        const char *hex = "0123456789abcdef";
        for (unsigned char c : s) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += char(c);
            } else if (c < 32) {
                out += "\\u00";
                out += hex[c >> 4];
                out += hex[c & 15];
            } else
                out += char(c);
        }
        return out + '"';
    }
    std::string dump() const {
        switch (type) {
        case Null:
            return "null";
        case Boolean:
            return boolean ? "true" : "false";
        case Number:
            return std::to_string(number);
        case String:
            return quote(string);
        case Array: {
            std::string out = "[";
            for (const auto &v : array) {
                if (out.size() > 1)
                    out += ',';
                out += v.dump();
            }
            return out + ']';
        }
        case Object: {
            std::string out = "{";
            for (const auto &p : object) {
                if (out.size() > 1)
                    out += ',';
                out += quote(p.first) + ':' + p.second.dump();
            }
            return out + '}';
        }
        }
        throw std::runtime_error("invalid JSON type");
    }
    static Json parse(const std::string &input, size_t maxSize = 65536) {
        if (input.size() > maxSize || !validUtf8(input))
            throw std::runtime_error("invalid JSON size or encoding");
        struct Parser {
            const std::string &s;
            size_t p = 0;
            void ws() {
                while (p < s.size() &&
                       (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n'))
                    ++p;
            }
            char take() {
                if (p >= s.size())
                    throw std::runtime_error("truncated JSON");
                return s[p++];
            }
            void expect(char c) {
                if (take() != c)
                    throw std::runtime_error("invalid JSON");
            }
            uint32_t hex() {
                uint32_t n = 0;
                for (int i = 0; i < 4; ++i) {
                    char c = take();
                    n <<= 4;
                    if (c >= '0' && c <= '9')
                        n += c - '0';
                    else if (c >= 'a' && c <= 'f')
                        n += c - 'a' + 10;
                    else if (c >= 'A' && c <= 'F')
                        n += c - 'A' + 10;
                    else
                        throw std::runtime_error("invalid escape");
                }
                return n;
            }
            std::string text() {
                expect('"');
                std::string out;
                while (true) {
                    unsigned char c = take();
                    if (c == '"')
                        return out;
                    if (c < 32)
                        throw std::runtime_error("control character");
                    if (c != '\\') {
                        out += char(c);
                        continue;
                    }
                    c = take();
                    switch (c) {
                    case '"':
                    case '\\':
                    case '/':
                        out += char(c);
                        break;
                    case 'b':
                        out += '\b';
                        break;
                    case 'f':
                        out += '\f';
                        break;
                    case 'n':
                        out += '\n';
                        break;
                    case 'r':
                        out += '\r';
                        break;
                    case 't':
                        out += '\t';
                        break;
                    case 'u': {
                        uint32_t n = hex();
                        if (n >= 0xd800 && n <= 0xdbff) {
                            expect('\\');
                            expect('u');
                            uint32_t l = hex();
                            if (l < 0xdc00 || l > 0xdfff)
                                throw std::runtime_error("invalid surrogate");
                            n = 0x10000 + ((n - 0xd800) << 10) + (l - 0xdc00);
                        } else if (n >= 0xdc00 && n <= 0xdfff)
                            throw std::runtime_error("invalid surrogate");
                        Json::utf8(out, n);
                        break;
                    }
                    default:
                        throw std::runtime_error("invalid escape");
                    }
                }
            }
            Json value(int depth = 0) {
                if (depth > 16)
                    throw std::runtime_error("JSON nesting limit");
                ws();
                if (p == s.size())
                    throw std::runtime_error("empty JSON");
                char c = s[p];
                if (c == '"')
                    return Json(text());
                if (c == '{' || c == '[') {
                    ++p;
                    Json v = c == '{' ? Json::obj() : Json::list();
                    ws();
                    char end = c == '{' ? '}' : ']';
                    if (p < s.size() && s[p] == end) {
                        ++p;
                        return v;
                    }
                    while (true) {
                        ws();
                        if (c == '{') {
                            std::string key = text();
                            ws();
                            expect(':');
                            auto item = value(depth + 1);
                            if (!v.object.emplace(key, std::move(item)).second)
                                throw std::runtime_error("duplicate key");
                        } else
                            v.array.push_back(value(depth + 1));
                        ws();
                        char sep = take();
                        if (sep == end)
                            return v;
                        if (sep != ',')
                            throw std::runtime_error("invalid separator");
                    }
                }
                for (const auto &literal :
                     {std::string("true"), std::string("false"), std::string("null")}) {
                    if (s.compare(p, literal.size(), literal) == 0) {
                        p += literal.size();
                        return literal == "null" ? Json() : Json(literal == "true");
                    }
                }
                size_t start = p;
                if (c == '-')
                    ++p;
                if (p == s.size() || s[p] < '0' || s[p] > '9')
                    throw std::runtime_error("expected integer");
                if (s[p] == '0')
                    ++p;
                else
                    while (p < s.size() && s[p] >= '0' && s[p] <= '9')
                        ++p;
                std::string token = s.substr(start, p - start);
                size_t used = 0;
                auto n = std::stoll(token, &used);
                if (used != token.size())
                    throw std::runtime_error("invalid integer");
                return Json(int64_t(n));
            }
        } parser{input};
        auto v = parser.value();
        parser.ws();
        if (parser.p != input.size())
            throw std::runtime_error("trailing JSON");
        return v;
    }
};
inline Json event(const std::string &name) {
    auto j = Json::obj();
    j["version"] = 1;
    j["event"] = name;
    return j;
}
} // namespace phone
