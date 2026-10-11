#include "ipc_server.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <iostream>
#include <algorithm>
#include <cstring>

IpcServer::IpcServer(const std::string& socketPath)
    : socketPath(socketPath) {}

IpcServer::~IpcServer() {
    stop();
}

bool IpcServer::start() {
    if (running) return true;

    // Unlink any pre-existing socket file
    unlink(socketPath.c_str());

    serverFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (serverFd < 0) {
        std::cerr << "[IPC Server] socket() failed" << std::endl;
        return false;
    }

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socketPath.c_str(), sizeof(addr.sun_path) - 1);

    if (bind(serverFd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "[IPC Server] bind() to " << socketPath << " failed" << std::endl;
        close(serverFd);
        serverFd = -1;
        return false;
    }

    if (listen(serverFd, 5) < 0) {
        std::cerr << "[IPC Server] listen() failed" << std::endl;
        close(serverFd);
        serverFd = -1;
        return false;
    }

    running = true;
    listenThread = std::thread(&IpcServer::acceptLoop, this);
    std::cout << "[IPC Server] Listening on " << socketPath << std::endl;
    return true;
}

void IpcServer::stop() {
    if (!running) return;
    running = false;

    if (serverFd >= 0) {
        // Shutdown and close to unblock accept()
        shutdown(serverFd, SHUT_RDWR);
        close(serverFd);
        serverFd = -1;
    }

    if (listenThread.joinable()) {
        listenThread.join();
    }

    std::lock_guard<std::mutex> lock(clientsMutex);
    for (int fd : clientFds) {
        close(fd);
    }
    clientFds.clear();

    unlink(socketPath.c_str());
}

void IpcServer::acceptLoop() {
    while (running) {
        struct sockaddr_un clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(serverFd, (struct sockaddr*)&clientAddr, &clientLen);

        if (clientFd < 0) {
            if (!running) break;
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clientFds.push_back(clientFd);
        }

        std::cout << "[IPC Server] UI client connected (fd=" << clientFd << ")" << std::endl;
        std::thread(&IpcServer::handleClient, this, clientFd).detach();
    }
}

void IpcServer::handleClient(int clientFd) {
    std::string buffer;
    char chunk[256];

    while (running) {
        ssize_t bytes = read(clientFd, chunk, sizeof(chunk));
        if (bytes <= 0) {
            break; // Client disconnected
        }

        buffer.append(chunk, bytes);
        size_t newlinePos;
        while ((newlinePos = buffer.find('\n')) != std::string::npos) {
            std::string line = buffer.substr(0, newlinePos);
            buffer.erase(0, newlinePos + 1);

            // Trim CR if present
            if (!line.empty() && line.back() == '\r') line.pop_back();

            if (!line.empty() && actionHandler) {
                actionHandler(line, clientFd);
            }
        }
    }

    removeClient(clientFd);
    close(clientFd);
    std::cout << "[IPC Server] UI client disconnected (fd=" << clientFd << ")" << std::endl;
}

void IpcServer::removeClient(int clientFd) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    clientFds.erase(std::remove(clientFds.begin(), clientFds.end(), clientFd), clientFds.end());
}

void IpcServer::broadcastEvent(const std::string& eventJson) {
    std::string payload = eventJson;
    if (payload.empty() || payload.back() != '\n') {
        payload.push_back('\n');
    }

    std::lock_guard<std::mutex> lock(clientsMutex);
    for (auto it = clientFds.begin(); it != clientFds.end();) {
        ssize_t written = write(*it, payload.c_str(), payload.length());
        if (written < 0) {
            close(*it);
            it = clientFds.erase(it);
        } else {
            ++it;
        }
    }
}
