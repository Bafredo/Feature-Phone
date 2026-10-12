#include "runtime.h"
#include <fstream>
#include <iostream>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
extern char **environ;
static volatile sig_atomic_t quit = 0;
static void handler(int) {
    quit = 1;
}
int main(int argc, char **argv) {
    if (argc < 2)
        return 2;
    signal(SIGTERM, handler);
    signal(SIGINT, handler);
    int backoff = 1, failures = 0;
    auto window = phone::nowMs();
    pid_t child = -1;
    auto health = phone::env("FEATUREPHONE_RUNTIME_DIR", "/run") + "/" +
                  std::string(argv[1]).substr(std::string(argv[1]).rfind('/') + 1) + ".health";
    auto logPath = health.substr(0, health.size() - 7) + ".log";
    auto capture = [&](int fd) {
        char bytes[2048];
        ssize_t count;
        // Bound work per tick so a noisy child cannot prevent shutdown.
        for (int reads = 0; reads < 32 && (count = read(fd, bytes, sizeof(bytes))) > 0; ++reads) {
            struct stat info{};
            if (stat(logPath.c_str(), &info) == 0 && info.st_size + count > 65536)
                rename(logPath.c_str(), (logPath + ".1").c_str());
            int output =
                open(logPath.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0600);
            if (output >= 0) {
                ssize_t offset = 0;
                while (offset < count) {
                    auto n = write(output, bytes + offset, size_t(count - offset));
                    if (n < 0 && errno == EINTR)
                        continue;
                    if (n <= 0)
                        break;
                    offset += n;
                }
                close(output);
            }
        }
    };
    while (!quit) {
        int pipeFds[2];
        if (pipe2(pipeFds, O_CLOEXEC) < 0)
            return 1;
        fcntl(pipeFds[0], F_SETFL, O_NONBLOCK);
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDOUT_FILENO);
        posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDERR_FILENO);
        posix_spawn_file_actions_addclose(&actions, pipeFds[0]);
        posix_spawn_file_actions_addclose(&actions, pipeFds[1]);
        posix_spawnattr_t attr;
        posix_spawnattr_init(&attr);
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
        posix_spawnattr_setpgroup(&attr, 0);
        int error = posix_spawn(&child, argv[1], &actions, &attr, argv + 1, environ);
        posix_spawn_file_actions_destroy(&actions);
        close(pipeFds[1]);
        posix_spawnattr_destroy(&attr);
        auto started = phone::nowMs();
        int status = 0;
        {
            std::ofstream h(health);
            h << (error ? "spawn_failed" : "running") << '\n';
        }
        if (!error) {
            while (!quit) {
                capture(pipeFds[0]);
                auto result = waitpid(child, &status, WNOHANG);
                if (result == child)
                    break;
                if (result < 0 && errno != EINTR)
                    break;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        capture(pipeFds[0]);
        close(pipeFds[0]);
        if (quit) {
            if (!error) {
                kill(-child, SIGTERM);
                auto deadline = phone::nowMs() + 5000;
                bool reaped = false;
                while (phone::nowMs() < deadline) {
                    if (waitpid(child, &status, WNOHANG) == child) {
                        reaped = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
                if (!reaped) {
                    kill(-child, SIGKILL);
                    waitpid(child, &status, 0);
                }
            }
            break;
        }
        if (phone::nowMs() - window > 60000) {
            failures = 0;
            window = phone::nowMs();
        }
        if (++failures >= 5) {
            std::ofstream h(health);
            h << "failed: restart limit reached\n";
            std::cerr << argv[1] << ": restart limit reached\n";
            return 1;
        }
        if (phone::nowMs() - started > 30000)
            backoff = 1;
        {
            std::ofstream h(health);
            h << "restarting\n";
        }
        for (int t = 0; !quit && t < backoff * 10; ++t)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        backoff = std::min(backoff * 2, 16);
    }
    std::ofstream h(health);
    h << "stopped\n";
    return 0;
}
