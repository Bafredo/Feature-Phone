#pragma once
#include "json.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace phone {
inline std::string env(const char *name, const std::string &fallback) {
    const char *s = std::getenv(name);
    return s && *s ? s : fallback;
}
inline std::string socketPath(const std::string &service) {
    return env("FEATUREPHONE_RUNTIME_DIR", "/run") + "/" + service + ".sock";
}
inline std::string dataPath() {
#ifdef TARGET_EMBEDDED
    return env("FEATUREPHONE_DATA_DIR", "/data");
#else
    return env("FEATUREPHONE_DATA_DIR",
               env("XDG_DATA_HOME", env("HOME", "/tmp") + "/.local/share") + "/featurephone");
#endif
}
inline int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
inline bool sendAll(int fd, const std::string &data, int timeout = 250) {
    size_t pos = 0;
    auto deadline = nowMs() + timeout;
    while (pos < data.size()) {
        ssize_t n = ::send(fd, data.data() + pos, data.size() - pos, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n > 0) {
            pos += size_t(n);
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            int left = int(deadline - nowMs());
            if (left <= 0)
                return false;
            pollfd p{fd, POLLOUT, 0};
            if (::poll(&p, 1, left) <= 0)
                return false;
            continue;
        }
        return false;
    }
    return true;
}
inline int connectSocket(const std::string &path, int timeout = 250) {
    if (path.size() >= sizeof(sockaddr_un::sun_path))
        return -1;
    int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return -1;
    sockaddr_un a{};
    a.sun_family = AF_UNIX;
    std::copy(path.begin(), path.end(), a.sun_path);
    if (::connect(fd, reinterpret_cast<sockaddr *>(&a), sizeof(a)) < 0) {
        if (errno != EINPROGRESS) {
            ::close(fd);
            return -1;
        }
        pollfd p{fd, POLLOUT, 0};
        int error = 0;
        socklen_t len = sizeof(error);
        if (::poll(&p, 1, timeout) <= 0 || getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &len) < 0 ||
            error) {
            ::close(fd);
            return -1;
        }
    }
    return fd;
}
inline bool validNumber(const std::string &s) {
    return !s.empty() && s.size() <= 32 &&
           s.find_first_not_of("0123456789+*#") == std::string::npos;
}
} // namespace phone
