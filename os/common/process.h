#pragma once
#include "runtime.h"
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <vector>
extern char **environ;
namespace phone {
struct ProcessResult {
    bool ok = false;
    std::string output, error;
};
inline ProcessResult run(const std::vector<std::string> &args, int timeoutMs = 8000) {
    if (args.empty())
        return {false, "", "empty command"};
    int pipefd[2];
    if (pipe2(pipefd, O_CLOEXEC) < 0)
        return {false, "", "pipe failed"};
    fcntl(pipefd[0], F_SETFL, O_NONBLOCK);
    std::vector<char *> argv;
    for (const auto &a : args)
        argv.push_back(const_cast<char *>(a.c_str()));
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, pipefd[0]);
    posix_spawn_file_actions_addclose(&actions, pipefd[1]);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    pid_t pid = -1;
    int spawned = posix_spawnp(&pid, argv[0], &actions, &attr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attr);
    close(pipefd[1]);
    if (spawned) {
        close(pipefd[0]);
        return {false, "", "command unavailable"};
    }
    ProcessResult result;
    auto deadline = nowMs() + timeoutMs;
    int status = 0;
    bool finished = false;
    while (nowMs() < deadline) {
        char buffer[4096];
        ssize_t n;
        while ((n = read(pipefd[0], buffer, sizeof(buffer))) > 0) {
            if (result.output.size() + size_t(n) > 65536) {
                result.error = "command output limit";
                break;
            }
            result.output.append(buffer, size_t(n));
        }
        if (!result.error.empty())
            break;
        if (waitpid(pid, &status, WNOHANG) == pid) {
            finished = true;
            break;
        }
        pollfd p{pipefd[0], POLLIN, 0};
        poll(&p, 1, 20);
    }
    if (!finished) {
        kill(-pid, SIGKILL);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }
        if (result.error.empty())
            result.error = "command timed out";
    } else {
        char buffer[4096];
        ssize_t n;
        while ((n = read(pipefd[0], buffer, sizeof(buffer))) > 0) {
            if (result.output.size() + size_t(n) > 65536) {
                result.error = "command output limit";
                break;
            }
            result.output.append(buffer, size_t(n));
        }
        result.ok = result.error.empty() && WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (!result.ok && result.error.empty())
            result.error = "system command failed";
    }
    close(pipefd[0]);
    return result;
}
} // namespace phone
