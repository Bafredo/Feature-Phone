#include "telephony_client.h"
#include <ctime>
using phone::Json;
TelephonyClient &TelephonyClient::getInstance() {
    static TelephonyClient instance;
    return instance;
}
TelephonyClient::~TelephonyClient() {
    disconnect();
}
bool TelephonyClient::connect(const std::string &path) {
    disconnect();
    socketPath = path;
    running = true;
    reader = std::thread(&TelephonyClient::readerLoop, this);
    return true;
}
void TelephonyClient::disconnect() {
    running = false;
    {
        std::lock_guard<std::mutex> l(ioMutex);
        if (fd >= 0)
            shutdown(fd, SHUT_RDWR);
    }
    if (reader.joinable())
        reader.join();
    connected = false;
}
void TelephonyClient::queue(Json e) {
    std::lock_guard<std::mutex> l(queueMutex);
    if (events.size() >= 256) {
        events.clear();
        auto warn = phone::event("service_error");
        warn["message"] = "UI events overflowed; reconnecting";
        events.push_back(warn);
        std::lock_guard<std::mutex> io(ioMutex);
        if (fd >= 0)
            shutdown(fd, SHUT_RDWR);
    }
    events.push_back(std::move(e));
}
bool TelephonyClient::sendAction(Json req) {
    auto id = std::to_string(std::time(nullptr)) + ":" + std::to_string(getpid()) + ":" +
              std::to_string(++sequence);
    req["version"] = 1;
    req["id"] = id;
    auto action = req.at("action").str();
    bool ok = false;
    {
        std::lock_guard<std::mutex> lock(ioMutex);
        if (fd >= 0 && connected) {
            ok = phone::sendAll(fd, req.dump() + "\n", 50);
            if (ok)
                pending[id] = {action, phone::nowMs() + 35000};
            else
                shutdown(fd, SHUT_RDWR);
        }
    }
    if (!ok) {
        auto e = phone::event("result");
        e["action"] = action;
        e["id"] = id;
        e["ok"] = false;
        e["error"] = "service unavailable";
        queue(e);
    }
    return ok;
}
static Json request(const std::string &action) {
    auto j = Json::obj();
    j["action"] = action;
    return j;
}
bool TelephonyClient::dial(const std::string &n) {
    auto j = request("dial");
    j["number"] = n;
    return sendAction(j);
}
bool TelephonyClient::answer() {
    return sendAction(request("answer"));
}
bool TelephonyClient::hangup() {
    return sendAction(request("hangup"));
}
bool TelephonyClient::sendSms(const std::string &n, const std::string &t) {
    auto j = request("send_sms");
    j["recipient"] = n;
    j["text"] = t;
    return sendAction(j);
}
bool TelephonyClient::sendUssd(const std::string &code) {
    auto j = request("send_ussd");
    j["code"] = code;
    return sendAction(j);
}
bool TelephonyClient::cancelUssd() {
    return sendAction(request("cancel_ussd"));
}
bool TelephonyClient::sendStkResponse(bool ok, const std::string &text) {
    auto j = request("stk_response");
    j["session"] = stkSession;
    j["status"] = ok ? "ok" : "cancel";
    j["text"] = text;
    return sendAction(j);
}
void TelephonyClient::pump() {
    std::deque<Json> work;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        work.swap(events);
    }
    for (const auto &e : work)
        dispatchEvent(e);
}
void TelephonyClient::dispatchEvent(const Json &j) {
    auto name = j.at("event").str();
    if (name == "stk_prompt")
        stkSession = j.at("session").str();
    if (name == "stk_end")
        stkSession.clear();
    if (name == "incoming_call" && handlers.onIncomingCall)
        handlers.onIncomingCall(j.at("number").str(), j.at("name").str());
    else if (name == "call_connected" && handlers.onCallConnected)
        handlers.onCallConnected(j.at("number").str());
    else if (name == "call_ended" && handlers.onCallEnded)
        handlers.onCallEnded(j.at("reason").str());
    else if (name == "sms_received" && handlers.onSmsReceived)
        handlers.onSmsReceived(j.at("sender").str(), j.at("text").str(), j.at("flash").flag());
    else if (name == "ussd_response" && handlers.onUssdResponse)
        handlers.onUssdResponse(j.at("message").str(), j.at("session_active").flag());
    else if (name == "stk_prompt" && handlers.onStkPrompt)
        handlers.onStkPrompt(j.at("cmd").str(), j.at("title").str(), j.at("text").str(),
                             j.at("is_pin").flag());
    if ((name == "state" || name == "signal_update") && handlers.onSignalUpdate)
        handlers.onSignalUpdate(int(j.at("bars").integer()), int(j.at("csq").integer()),
                                j.at("carrier").str("No service"));
    if (handlers.onEvent)
        handlers.onEvent(j);
}
void TelephonyClient::readerLoop() {
    int retry = 100;
    std::string buffer;
    while (running) {
        if (!connected) {
            int next = phone::connectSocket(socketPath, 100);
            if (next < 0) {
                for (int t = 0; running && t < retry; t += 50)
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                retry = std::min(retry * 2, 2000);
                continue;
            }
            {
                std::lock_guard<std::mutex> lock(ioMutex);
                fd = next;
                connected = true;
            }
            buffer.clear();
            retry = 100;
            auto e = phone::event("service_connected");
            queue(e);
            sendAction(request("get_state"));
        }
        int active;
        {
            std::lock_guard<std::mutex> lock(ioMutex);
            active = fd;
        }
        pollfd p{active, POLLIN, 0};
        int result = poll(&p, 1, 100);
        bool failed = result < 0 && errno != EINTR;
        if (result > 0 && (p.revents & POLLIN)) {
            char data[4096];
            auto n = recv(active, data, sizeof(data), MSG_DONTWAIT);
            if (n > 0) {
                buffer.append(data, size_t(n));
                if (buffer.size() > 16384)
                    failed = true;
                size_t pos;
                while (!failed && (pos = buffer.find('\n')) != std::string::npos) {
                    auto line = buffer.substr(0, pos);
                    buffer.erase(0, pos + 1);
                    try {
                        auto e = Json::parse(line, 16384);
                        if (e.at("version").integer() != 1)
                            throw std::runtime_error("protocol version");
                        if (e.at("event").str() == "result") {
                            std::lock_guard<std::mutex> l(ioMutex);
                            pending.erase(e.at("id").str());
                        }
                        queue(std::move(e));
                    } catch (const std::exception &) {
                        failed = true;
                    }
                }
            } else if (n == 0 || (errno != EAGAIN && errno != EINTR))
                failed = true;
        }
        if (result > 0 && (p.revents & (POLLHUP | POLLERR | POLLNVAL)))
            failed = true;
        std::vector<Json> expired;
        {
            std::lock_guard<std::mutex> l(ioMutex);
            for (auto it = pending.begin(); it != pending.end();) {
                if (failed || phone::nowMs() >= it->second.deadline) {
                    auto e = phone::event("result");
                    e["id"] = it->first;
                    e["action"] = it->second.action;
                    e["ok"] = false;
                    e["status"] = "unknown";
                    e["error"] = "result unknown; check status before retrying";
                    expired.push_back(e);
                    it = pending.erase(it);
                } else
                    ++it;
            }
            if (failed && fd >= 0) {
                close(fd);
                fd = -1;
                connected = false;
            }
        }
        for (auto &e : expired)
            queue(e);
        if (failed) {
            auto e = phone::event("service_disconnected");
            queue(e);
        }
    }
    std::lock_guard<std::mutex> lock(ioMutex);
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
    pending.clear();
}
