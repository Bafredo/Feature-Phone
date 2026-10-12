#pragma once
#include "data_store.h"
#include <fstream>
#include <glob.h>
class PowerManager {
    std::string backlight, battery;
    int maximum = 0, brightness = 80;
    int64_t activity = phone::nowMs();
    bool asleep = false;
    static int read(const std::string &path, int fallback = -1) {
        std::ifstream f(path);
        int n = fallback;
        f >> n;
        return n;
    }

  public:
    PowerManager() {
        glob_t matches{};
        if (glob("/sys/class/backlight/*/brightness", 0, nullptr, &matches) == 0 &&
            matches.gl_pathc) {
            backlight = matches.gl_pathv[0];
            maximum = read(backlight.substr(0, backlight.rfind('/')) + "/max_brightness", 0);
        }
        globfree(&matches);
        glob_t batteries{};
        if (glob("/sys/class/power_supply/*/capacity", 0, nullptr, &batteries) == 0 &&
            batteries.gl_pathc)
            battery = batteries.gl_pathv[0];
        globfree(&batteries);
    }
    bool supportsBacklight() const {
        return maximum > 0;
    }
    bool sleeping() const {
        return asleep;
    }
    bool wake() {
        bool was = asleep;
        activity = phone::nowMs();
        asleep = false;
        if (was && maximum > 0) {
            std::ofstream out(backlight);
            out << maximum * brightness / 100;
        }
        return was;
    }
    int capacity() const {
        return battery.empty() ? -1 : read(battery);
    }
    bool charging() const {
        if (battery.empty())
            return false;
        std::ifstream f(battery.substr(0, battery.rfind('/')) + "/status");
        std::string status;
        f >> status;
        return status == "Charging";
    }
    void tick(bool interrupt = false) {
        auto settings = phone::data().read("settings", phone::Json::obj());
        int timeout = int(settings.at("timeout").integer(1));
        const int seconds[] = {15, 30, 60, 120, 0};
        timeout = std::clamp(timeout, 0, 4);
        if (interrupt)
            wake();
        asleep = seconds[timeout] > 0 && phone::nowMs() - activity > seconds[timeout] * 1000;
        brightness = std::clamp(int(settings.at("brightness").integer(80)), 10, 100);
        if (maximum > 0) {
            std::ofstream out(backlight);
            out << (asleep ? 0 : maximum * brightness / 100);
        }
    }
};
