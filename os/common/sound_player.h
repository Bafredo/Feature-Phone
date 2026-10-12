#pragma once
#include "runtime.h"
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
extern char **environ;
namespace phone {
// Audio is opt-in: the board must provide a qualified ALSA output path.
class SoundPlayer {
    pid_t child = -1;
    int64_t next = 0;
    std::string path = env("FEATUREPHONE_ALARM_SOUND", "");

  public:
    std::string error;
    ~SoundPlayer() {
        stop();
    }
    void stop() {
        if (child > 0) {
            kill(child, SIGTERM);
            auto deadline = nowMs() + 500;
            while (nowMs() < deadline) {
                if (waitpid(child, nullptr, WNOHANG) == child) {
                    child = -1;
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            kill(child, SIGKILL);
            waitpid(child, nullptr, 0);
            child = -1;
        }
    }
    void tick(bool active) {
        if (child > 0) {
            int status = 0;
            auto done = waitpid(child, &status, WNOHANG);
            if (done == child) {
                child = -1;
                if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
                    error = "Alarm audio output unavailable";
                else
                    error.clear();
            }
        }
        if (!active) {
            stop();
            next = 0;
            return;
        }
        if (path.empty() || child > 0 || nowMs() < next)
            return;
        next = nowMs() + 10000;
        std::string executable = "aplay", quiet = "-q";
        char *args[] = {executable.data(), quiet.data(), path.data(), nullptr};
        if (posix_spawnp(&child, executable.c_str(), nullptr, nullptr, args, environ) != 0) {
            child = -1;
            error = "Alarm audio player unavailable";
        }
    }
    bool configured() const {
        return !path.empty();
    }
};
} // namespace phone
