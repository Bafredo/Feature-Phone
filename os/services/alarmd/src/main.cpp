#include "../../../common/sound_player.h"
#include "../../../common/store.h"
#include "../../telephonyd/include/ipc_server.h"
#include <csignal>
#include <ctime>
#include <deque>
#include <iostream>
#include <mutex>
using phone::Json;
static volatile sig_atomic_t quit = 0;
static void signalHandler(int) {
    quit = 1;
}
static std::string day(time_t now) {
    std::tm tm{};
    localtime_r(&now, &tm);
    char b[32];
    strftime(b, sizeof(b), "%Y-%m-%d", &tm);
    return b;
}
int main(int argc, char **argv) {
    auto path = phone::socketPath("alarmd");
    std::string clockFile;
    for (int i = 1; i < argc; ++i) {
        auto arg = std::string(argv[i]);
        if (arg == "--socket" && i + 1 < argc)
            path = argv[++i];
        else if (arg == "--clock-file" && i + 1 < argc)
            clockFile = argv[++i];
        else
            return 2;
    }
    auto readClock = [&]() {
        time_t now = time(nullptr);
        if (!clockFile.empty()) {
            std::ifstream f(clockFile);
            f >> now;
        }
        return now;
    };
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    phone::Store store;
    phone::SoundPlayer sound;
    IpcServer ipc(path);
    std::mutex mutex;
    std::deque<std::pair<std::string, int>> requests;
    ipc.setActionHandler([&](const std::string &s, int fd) {
        std::lock_guard<std::mutex> lock(mutex);
        if (requests.size() < 64)
            requests.emplace_back(s, fd);
    });
    if (!ipc.start())
        return 1;
    auto fallback = Json::obj();
    fallback["active"] = Json::list();
    fallback["fired"] = Json::list();
    fallback["last_checked"] = int64_t(readClock() - 60);
    auto state = store.read("alarm_state", fallback);
    if (!store.error.empty()) {
        std::cerr << store.error << '\n';
        return 1;
    }
    while (!quit) {
        auto now = readClock();
        auto alarms = store.read("alarms");
        bool changed = false;
        auto last = time_t(state.at("last_checked").integer(now - 60));
        if (now < last)
            last = now - 60; // Backward clock adjustment never clears the fired ledger.
        for (const auto &alarm : alarms.array) {
            if (!alarm.at("enabled").flag())
                continue;
            int hour = int(alarm.at("hour").integer(-1)),
                minute = int(alarm.at("minute").integer(-1));
            if (hour < 0 || hour > 23 || minute < 0 || minute > 59)
                continue;
            for (int previousDay = 0; previousDay < 2; ++previousDay) {
                std::tm tm{};
                localtime_r(&now, &tm);
                tm.tm_mday -= previousDay;
                tm.tm_hour = hour;
                tm.tm_min = minute;
                tm.tm_sec = 0;
                tm.tm_isdst = -1;
                time_t due = mktime(&tm);
                auto key = day(due) + ":" + alarm.at("id").str();
                bool fired = false;
                for (const auto &v : state.at("fired").array)
                    if (v.str() == key)
                        fired = true;
                if (!fired && due > last && due <= now) {
                    state["fired"].array.push_back(key);
                    changed = true;
                    if (now - due <= 1800) {
                        auto active = alarm;
                        active["key"] = key;
                        active["missed"] = now - due >= 60;
                        active["snooze_until"] = int64_t(0);
                        state["active"].array.push_back(active);
                    }
                }
            }
        }
        if (state["fired"].array.size() > 128)
            state["fired"].array.erase(state["fired"].array.begin(),
                                       state["fired"].array.end() - 128);
        // Commit the firing ledger before making a newly due alarm visible next tick.
        if (changed || now / 60 != last / 60) {
            state["last_checked"] = int64_t(now);
            if (!store.write("alarm_state", state)) {
                std::cerr << store.error << '\n';
                ipc.stop();
                return 1;
            }
        }
        bool sounding = false;
        for (const auto &a : state.at("active").array)
            if (a.at("snooze_until").integer() <= now)
                sounding = true;
        sound.tick(sounding);
        std::deque<std::pair<std::string, int>> work;
        {
            std::lock_guard<std::mutex> l(mutex);
            work.swap(requests);
        }
        for (const auto &item : work) {
            auto reply = phone::event("result");
            reply["ok"] = false;
            try {
                auto req = Json::parse(item.first, 16384);
                if (req.at("version").integer() != 1 || req.at("id").type != Json::String)
                    throw std::runtime_error("Invalid protocol");
                reply["id"] = req.at("id");
                auto action = req.at("action").str();
                reply["action"] = action;
                if (action == "dismiss" || action == "snooze") {
                    auto next = state;
                    auto key = req.at("key").str();
                    auto &active = next["active"].array;
                    auto it = std::find_if(active.begin(), active.end(),
                                           [&](const Json &a) { return a.at("key").str() == key; });
                    if (it == active.end())
                        throw std::runtime_error("Alarm no longer active");
                    if (action == "dismiss")
                        active.erase(it);
                    else
                        (*it)["snooze_until"] = int64_t(now + 300);
                    if (!store.write("alarm_state", next))
                        throw std::runtime_error(store.error);
                    state = next;
                } else if (action != "get_state")
                    throw std::runtime_error("Unsupported action");
                reply["ok"] = true;
                auto active = Json::list();
                for (const auto &a : state.at("active").array)
                    if (a.at("snooze_until").integer() <= now)
                        active.array.push_back(a);
                reply["active"] = active;
                reply["storage_error"] = store.health();
                reply["audio_configured"] = sound.configured();
                reply["audio_error"] = sound.error;
            } catch (const std::exception &e) {
                reply["error"] = e.what();
            }
            ipc.sendTo(item.second, reply.dump());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    ipc.stop();
    return 0;
}
