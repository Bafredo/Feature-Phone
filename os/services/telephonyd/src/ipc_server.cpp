#include "../include/ipc_server.h"
#include "../../../common/runtime.h"
#include <cstring>
#include <iostream>
#include <sys/stat.h>
#include <vector>

IpcServer::IpcServer(const std::string &path) : socketPath(path) {}
IpcServer::~IpcServer() {
    stop();
}
bool IpcServer::start() {
    if (running)
        return true;
    if (socketPath.size() >= sizeof(sockaddr_un::sun_path))
        return false;
    struct stat st{};
    if (lstat(socketPath.c_str(), &st) == 0) {
        if (!S_ISSOCK(st.st_mode) || st.st_uid != getuid())
            return false;
        int existing = phone::connectSocket(socketPath);
        if (existing >= 0) {
            close(existing);
            return false;
        }
        if (unlink(socketPath.c_str()) < 0)
            return false;
    }
    serverFd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (serverFd < 0)
        return false;
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::copy(socketPath.begin(), socketPath.end(), addr.sun_path);
    if (bind(serverFd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0 ||
        chmod(socketPath.c_str(), 0600) < 0 || listen(serverFd, 8) < 0) {
        close(serverFd);
        serverFd = -1;
        return false;
    }
    running = true;
    listenThread = std::thread(&IpcServer::acceptLoop, this);
    return true;
}
void IpcServer::stop() {
    running = false;
    if (listenThread.joinable())
        listenThread.join();
    std::lock_guard<std::mutex> lock(clientsMutex);
    for (const auto &c : clients)
        close(c.first);
    clients.clear();
    activity.clear();
    tokens.clear();
    if (serverFd >= 0) {
        close(serverFd);
        serverFd = -1;
        unlink(socketPath.c_str());
    }
}
bool IpcServer::sendTo(int token, const std::string &json) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    int fd = -1;
    for (const auto &entry : tokens)
        if (entry.second == token)
            fd = entry.first;
    if (fd < 0)
        return false;
    bool ok = phone::sendAll(fd, json + "\n", 50);
    if (!ok)
        shutdown(fd, SHUT_RDWR); // The I/O thread alone owns closing/removal.
    return ok;
}
void IpcServer::broadcastEvent(const std::string &json) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    for (const auto &c : clients)
        if (!phone::sendAll(c.first, json + "\n", 50))
            shutdown(c.first, SHUT_RDWR);
}
void IpcServer::acceptLoop() {
    while (running) {
        std::vector<pollfd> fds{{serverFd, POLLIN, 0}};
        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            for (const auto &c : clients)
                fds.push_back({c.first, POLLIN, 0});
        }
        if (poll(fds.data(), fds.size(), 100) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (fds[0].revents & POLLIN) {
            int fd = accept4(serverFd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
            if (fd >= 0) {
                std::lock_guard<std::mutex> lock(clientsMutex);
                if (clients.size() < 8) {
                    clients[fd] = "";
                    activity[fd] = phone::nowMs();
                    tokens[fd] = nextToken++;
                } else
                    close(fd);
            }
        }
        for (size_t i = 1; i < fds.size(); ++i) {
            int fd = fds[i].fd;
            std::vector<std::string> lines;
            bool remove = false;
            int token = 0;
            {
                std::lock_guard<std::mutex> lock(clientsMutex);
                auto it = clients.find(fd);
                if (it == clients.end())
                    continue;
                token = tokens[fd];
                if (fds[i].revents & POLLIN) {
                    char chunk[4096];
                    ssize_t n = recv(fd, chunk, sizeof(chunk), MSG_DONTWAIT);
                    if (n > 0) {
                        it->second.append(chunk, size_t(n));
                        activity[fd] = phone::nowMs();
                    } else if (n == 0 || (errno != EAGAIN && errno != EINTR))
                        remove = true;
                    if (it->second.size() > 16384)
                        remove = true;
                    size_t pos;
                    while (!remove && (pos = it->second.find('\n')) != std::string::npos) {
                        lines.push_back(it->second.substr(0, pos));
                        it->second.erase(0, pos + 1);
                    }
                }
                if (fds[i].revents & (POLLERR | POLLHUP | POLLNVAL))
                    remove = true;
                if (!it->second.empty() && phone::nowMs() - activity[fd] > 5000)
                    remove = true;
                if (remove) {
                    close(fd);
                    clients.erase(it);
                    activity.erase(fd);
                    tokens.erase(fd);
                }
            }
            if (!remove && actionHandler)
                for (const auto &line : lines)
                    if (!line.empty())
                        actionHandler(line, token);
        }
    }
}
