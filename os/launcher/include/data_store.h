#pragma once
#include "../../common/store.h"
#include <ctime>
namespace phone {
inline Store &data() {
    static Store store;
    return store;
}
inline std::string timestamp(int64_t seconds) {
    std::time_t value = seconds;
    std::tm tm{};
    localtime_r(&value, &tm);
    char out[32];
    strftime(out, sizeof(out), "%d %b %H:%M", &tm);
    return out;
}
} // namespace phone
