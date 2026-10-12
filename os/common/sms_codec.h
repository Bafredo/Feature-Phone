#pragma once
#include "json.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
namespace phone::sms {
inline std::vector<uint32_t> codepoints(const std::string &text) {
    if (!Json::validUtf8(text))
        throw std::runtime_error("invalid UTF-8");
    std::vector<uint32_t> out;
    for (size_t i = 0; i < text.size();) {
        uint32_t c = static_cast<unsigned char>(text[i++]);
        int n = 0;
        if (c >= 0xf0) {
            c &= 7;
            n = 3;
        } else if (c >= 0xe0) {
            c &= 15;
            n = 2;
        } else if (c >= 0xc0) {
            c &= 31;
            n = 1;
        }
        while (n--)
            c = (c << 6) | (static_cast<unsigned char>(text[i++]) & 63);
        out.push_back(c);
    }
    return out;
}
inline const std::vector<uint32_t> &alphabet() {
    static const auto a = codepoints(
        u8"@£$¥èéùìòÇ\nØø\rÅåΔ_ΦΓΛΩΠΨΣΘΞ\x1bÆæßÉ "
        u8"!\"#¤%&'()*+,-./"
        u8"0123456789:;<=>?¡ABCDEFGHIJKLMNOPQRSTUVWXYZÄÖÑÜ§¿abcdefghijklmnopqrstuvwxyzäöñüà");
    return a;
}
inline const std::map<int, uint32_t> &extensions() {
    static const std::map<int, uint32_t> a{{10, 12},   {20, '^'},    {40, '{'}, {41, '}'},
                                           {47, '\\'}, {60, '['},    {61, '~'}, {62, ']'},
                                           {64, '|'},  {101, 0x20ac}};
    return a;
}
inline std::vector<uint8_t> unhex(const std::string &hex) {
    if (hex.size() % 2 || hex.size() > 8192)
        throw std::runtime_error("invalid hex length");
    std::vector<uint8_t> out;
    auto nibble = [](char c) {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        throw std::runtime_error("invalid hex digit");
    };
    for (size_t i = 0; i < hex.size(); i += 2)
        out.push_back(uint8_t(nibble(hex[i]) * 16 + nibble(hex[i + 1])));
    return out;
}
inline std::string hex(const std::vector<uint8_t> &bytes) {
    const char *digits = "0123456789ABCDEF";
    std::string out;
    for (auto b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}
inline std::string decodeGsm(const std::vector<uint8_t> &units) {
    std::string out;
    bool escaped = false;
    for (auto c : units) {
        if (escaped) {
            auto i = extensions().find(c);
            if (i == extensions().end())
                throw std::runtime_error("unsupported GSM extension");
            Json::utf8(out, i->second);
            escaped = false;
        } else if (c == 27)
            escaped = true;
        else {
            if (c >= alphabet().size())
                throw std::runtime_error("invalid GSM character");
            Json::utf8(out, alphabet()[c]);
        }
    }
    if (escaped)
        throw std::runtime_error("truncated GSM extension");
    return out;
}
inline std::string decodeUcs(const std::vector<uint8_t> &bytes) {
    if (bytes.size() % 2)
        throw std::runtime_error("invalid UCS2 length");
    std::string out;
    for (size_t i = 0; i < bytes.size(); i += 2) {
        uint32_t c = uint32_t(bytes[i]) * 256 + bytes[i + 1];
        if (c >= 0xd800 && c <= 0xdfff)
            throw std::runtime_error("unsupported UCS2 surrogate");
        Json::utf8(out, c);
    }
    return out;
}
inline std::string decodeTextString(const std::string &hexText) {
    auto bytes = unhex(hexText);
    if (bytes.empty())
        return "";
    int coding = bytes.front();
    bytes.erase(bytes.begin());
    if (coding == 8 || coding == 0x80)
        return decodeUcs(bytes);
    if (coding == 4)
        return decodeGsm(bytes);
    throw std::runtime_error("unsupported SIM text encoding");
}
inline std::vector<uint8_t> unpack(const std::vector<uint8_t> &bytes, size_t count,
                                   size_t startBit = 0) {
    std::vector<uint8_t> units;
    for (size_t i = 0; i < count; ++i) {
        size_t bit = startBit + i * 7;
        uint8_t c = 0;
        for (int b = 0; b < 7; ++b) {
            size_t at = bit + size_t(b);
            if (at / 8 >= bytes.size())
                throw std::runtime_error("truncated septets");
            if (bytes[at / 8] & (1 << (at % 8)))
                c |= uint8_t(1 << b);
        }
        units.push_back(c);
    }
    return units;
}
struct Submit {
    std::string pdu;
    int length;
};
inline std::vector<Submit> encode(const std::string &recipient, const std::string &text,
                                  uint16_t reference) {
    bool international = !recipient.empty() && recipient[0] == '+';
    std::string digits = international ? recipient.substr(1) : recipient;
    if (digits.empty() || digits.size() > 20 ||
        digits.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("invalid SMS recipient");
    auto cps = codepoints(text);
    if (cps.empty() || cps.size() > 1024)
        throw std::runtime_error("SMS length must be 1 to 1024 characters");
    std::vector<uint8_t> gsm;
    bool unicode = false;
    for (auto c : cps) {
        auto i = std::find(alphabet().begin(), alphabet().end(), c);
        if (i != alphabet().end() && c != 27)
            gsm.push_back(uint8_t(i - alphabet().begin()));
        else {
            bool found = false;
            for (const auto &ext : extensions())
                if (ext.second == c) {
                    gsm.push_back(27);
                    gsm.push_back(uint8_t(ext.first));
                    found = true;
                    break;
                }
            if (!found)
                unicode = true;
        }
        if (c > 0xffff || (c >= 0xd800 && c <= 0xdfff))
            throw std::runtime_error("SMS supports UCS2 characters; emoji are unavailable");
    }
    size_t units = unicode ? cps.size() : gsm.size();
    size_t single = unicode ? 70 : 160, multi = unicode ? 66 : 152;
    std::vector<std::vector<uint8_t>> parts;
    for (size_t offset = 0; offset < units;) {
        size_t n = std::min(units - offset, units > single ? multi : single);
        if (!unicode && offset + n < units && gsm[offset + n - 1] == 27)
            --n;
        std::vector<uint8_t> part;
        if (unicode) {
            for (size_t i = offset; i < offset + n; ++i) {
                part.push_back(uint8_t(cps[i] >> 8));
                part.push_back(uint8_t(cps[i]));
            }
        } else
            part.assign(gsm.begin() + offset, gsm.begin() + offset + n);
        parts.push_back(part);
        offset += n;
    }
    if (parts.size() > 16)
        throw std::runtime_error("too many SMS segments");
    std::vector<Submit> result;
    for (size_t i = 0; i < parts.size(); ++i) {
        bool concat = parts.size() > 1;
        std::vector<uint8_t> pdu{0, uint8_t(concat ? 0x51 : 0x11), 0, uint8_t(digits.size()),
                                 uint8_t(international ? 0x91 : 0x81)};
        for (size_t d = 0; d < digits.size(); d += 2)
            pdu.push_back(uint8_t((digits[d] - '0') |
                                  ((d + 1 < digits.size() ? digits[d + 1] - '0' : 15) << 4)));
        pdu.push_back(0);
        pdu.push_back(unicode ? 8 : 0);
        pdu.push_back(0xaa);
        std::vector<uint8_t> header;
        if (concat)
            header = {6,
                      8,
                      4,
                      uint8_t(reference >> 8),
                      uint8_t(reference),
                      uint8_t(parts.size()),
                      uint8_t(i + 1)};
        std::vector<uint8_t> data = header;
        int udl = 0;
        if (unicode) {
            data.insert(data.end(), parts[i].begin(), parts[i].end());
            udl = int(data.size());
        } else {
            size_t headerSeptets = (header.size() * 8 + 6) / 7;
            udl = int(headerSeptets + parts[i].size());
            data.resize((size_t(udl) * 7 + 7) / 8, 0);
            for (size_t n = 0; n < parts[i].size(); ++n)
                for (int bit = 0; bit < 7; ++bit)
                    if (parts[i][n] & (1 << bit)) {
                        size_t at = (headerSeptets + n) * 7 + size_t(bit);
                        data[at / 8] |= uint8_t(1 << (at % 8));
                    }
        }
        if (data.size() > 140)
            throw std::runtime_error("invalid segment size");
        pdu.push_back(uint8_t(udl));
        pdu.insert(pdu.end(), data.begin(), data.end());
        result.push_back({hex(pdu), int(pdu.size()) - 1});
    }
    return result;
}
struct Deliver {
    std::string sender, text, stamp;
    int reference = -1, total = 1, part = 1;
    bool flash = false;
};
inline Deliver decode(const std::string &input) {
    auto bytes = unhex(input);
    size_t pos = 0;
    auto take = [&]() {
        if (pos >= bytes.size())
            throw std::runtime_error("truncated SMS PDU");
        return bytes[pos++];
    };
    auto skip = [&](size_t count) {
        if (count > bytes.size() - pos)
            throw std::runtime_error("truncated SMS PDU");
        pos += count;
    };
    int sca = take();
    skip(size_t(sca));
    int first = take();
    if ((first & 3) != 0)
        throw std::runtime_error("not SMS-DELIVER");
    Deliver out;
    int length = take(), toa = take();
    if (length > 40)
        throw std::runtime_error("invalid sender length");
    if ((toa & 0x70) == 0x50) {
        int octets = (length + 1) / 2;
        std::vector<uint8_t> address;
        for (int i = 0; i < octets; ++i)
            address.push_back(take());
        out.sender = decodeGsm(unpack(address, size_t(length * 4 / 7)));
    } else {
        if ((toa & 0x70) == 0x10)
            out.sender = "+";
        for (int i = 0; i < (length + 1) / 2; ++i) {
            int b = take();
            int low = b & 15, high = b >> 4;
            if (low > 9 || (i * 2 + 1 < length && high > 9))
                throw std::runtime_error("invalid sender digits");
            out.sender += char('0' + low);
            if (i * 2 + 1 < length)
                out.sender += char('0' + high);
        }
    }
    take();
    int dcs = take();
    std::vector<uint8_t> stamp;
    for (int i = 0; i < 7; ++i)
        stamp.push_back(take());
    out.stamp = hex(stamp);
    int udl = take();
    std::vector<uint8_t> data(bytes.begin() + pos, bytes.end());
    bool unicode = (dcs & 0x0c) == 8;
    bool gsm = (dcs & 0x0c) == 0;
    if ((dcs & 0xc0) != 0 && ((dcs & 0xf0) != 0xf0))
        throw std::runtime_error("unsupported SMS coding scheme");
    if ((dcs & 0xc0) == 0 && (dcs & 0x20))
        throw std::runtime_error("compressed SMS unavailable");
    out.flash = (dcs & 0x10) && (dcs & 3) == 0;
    size_t headerBytes = 0;
    if (first & 0x40) {
        if (data.empty())
            throw std::runtime_error("missing SMS header");
        headerBytes = size_t(data[0]) + 1;
        if (headerBytes > data.size())
            throw std::runtime_error("invalid SMS header length");
        size_t i = 1;
        while (i < headerBytes) {
            if (i + 2 > headerBytes)
                throw std::runtime_error("invalid SMS header");
            int id = data[i++], len = data[i++];
            if (i + size_t(len) > headerBytes)
                throw std::runtime_error("truncated SMS header");
            if (id == 0 && len == 3) {
                out.reference = data[i];
                out.total = data[i + 1];
                out.part = data[i + 2];
            }
            if (id == 8 && len == 4) {
                out.reference = data[i] * 256 + data[i + 1];
                out.total = data[i + 2];
                out.part = data[i + 3];
            }
            if (id == 0x24 || id == 0x25)
                throw std::runtime_error("national SMS alphabet unavailable");
            i += size_t(len);
        }
    }
    if (out.total < 1 || out.total > 16 || out.part < 1 || out.part > out.total)
        throw std::runtime_error("invalid concatenation");
    if (unicode) {
        if (udl > 140 || size_t(udl) > data.size() || size_t(udl) < headerBytes)
            throw std::runtime_error("invalid UCS2 payload length");
        out.text = decodeUcs(std::vector<uint8_t>(data.begin() + headerBytes, data.begin() + udl));
    } else if (gsm) {
        size_t headerSeptets = (headerBytes * 8 + 6) / 7;
        if (udl > 160 || size_t(udl) < headerSeptets)
            throw std::runtime_error("invalid GSM payload length");
        out.text = decodeGsm(unpack(data, size_t(udl) - headerSeptets, headerSeptets * 7));
    } else
        throw std::runtime_error("binary SMS unavailable");
    return out;
}
inline std::string fingerprint(const std::string &s) {
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char c : s) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    return std::to_string(hash);
}
} // namespace phone::sms
