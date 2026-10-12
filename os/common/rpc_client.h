#pragma once
#include "runtime.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
namespace phone {
class RpcClient {
    std::string path;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Json> requests, results;
    std::thread worker;
    std::atomic<bool> running{true};
    unsigned sequence = 0;
    void loop() {
        while (running) {
            Json req;
            {
                std::unique_lock<std::mutex> l(mutex);
                cv.wait_for(l, std::chrono::milliseconds(100),
                            [&] { return !requests.empty() || !running; });
                if (!running)
                    break;
                if (requests.empty())
                    continue;
                req = std::move(requests.front());
                requests.pop_front();
            }
            auto reply = event("result");
            reply["action"] = req.at("action");
            reply["id"] = req.at("id");
            reply["ok"] = false;
            reply["error"] = "Service unavailable";
            int fd = connectSocket(path);
            bool sent = fd >= 0 && sendAll(fd, req.dump() + "\n");
            if (sent) {
                auto deadline = nowMs() + 20000;
                std::string buffer;
                bool done = false;
                while (running && nowMs() < deadline && !done) {
                    pollfd p{fd, POLLIN, 0};
                    if (poll(&p, 1, 100) <= 0)
                        continue;
                    char chunk[4096];
                    auto n = recv(fd, chunk, sizeof(chunk), MSG_DONTWAIT);
                    if (n <= 0)
                        break;
                    buffer.append(chunk, size_t(n));
                    if (buffer.size() > 16384)
                        break;
                    size_t pos;
                    while ((pos = buffer.find('\n')) != std::string::npos) {
                        auto line = buffer.substr(0, pos);
                        buffer.erase(0, pos + 1);
                        try {
                            auto response = Json::parse(line, 16384);
                            if (response.at("id").str() == req.at("id").str() &&
                                response.at("version").integer() == 1) {
                                reply = response;
                                done = true;
                                break;
                            }
                        } catch (const std::exception &) {
                            done = true;
                            reply["error"] = "Invalid service response";
                        }
                    }
                }
                if (!done) {
                    reply["error"] = "Result unknown; refresh status";
                    reply["status"] = "unknown";
                }
            }
            if (fd >= 0)
                close(fd);
            {
                std::lock_guard<std::mutex> l(mutex);
                if (results.size() < 32)
                    results.push_back(reply);
            }
        }
    }

  public:
    explicit RpcClient(std::string service)
        : path(socketPath(service)), worker([this] { loop(); }) {}
    ~RpcClient() {
        running = false;
        cv.notify_all();
        if (worker.joinable())
            worker.join();
    }
    bool request(Json req) {
        std::lock_guard<std::mutex> l(mutex);
        if (requests.size() >= 8)
            return false;
        req["version"] = 1;
        req["id"] = std::to_string(getpid()) + ":" + std::to_string(nowMs()) + ":" +
                    std::to_string(++sequence);
        requests.push_back(req);
        cv.notify_one();
        return true;
    }
    std::deque<Json> pump() {
        std::lock_guard<std::mutex> l(mutex);
        std::deque<Json> out;
        out.swap(results);
        return out;
    }
};
} // namespace phone
