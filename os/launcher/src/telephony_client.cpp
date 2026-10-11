#include "telephony_client.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <iostream>
#include <sstream>
#include <cstring>

TelephonyClient& TelephonyClient::getInstance() {
    static TelephonyClient instance;
    return instance;
}

TelephonyClient::TelephonyClient() = default;

TelephonyClient::~TelephonyClient() {
    disconnect();
}

bool TelephonyClient::connect(const std::string& sockPath) {
    disconnect();
    socketPath = sockPath;

    clientFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (clientFd < 0) {
        std::cerr << "[TelephonyClient] Failed to create socket" << std::endl;
        return false;
    }

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socketPath.c_str(), sizeof(addr.sun_path) - 1);

    if (::connect(clientFd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "[TelephonyClient] Failed to connect to " << socketPath << std::endl;
        close(clientFd);
        clientFd = -1;
        return false;
    }

    connected = true;
    running = true;
    readerThread = std::thread(&TelephonyClient::readerLoop, this);
    std::cout << "[TelephonyClient] Connected to daemon at " << socketPath << std::endl;
    return true;
}

void TelephonyClient::disconnect() {
    if (!running) return;
    running = false;
    connected = false;

    if (clientFd >= 0) {
        shutdown(clientFd, SHUT_RDWR);
        close(clientFd);
        clientFd = -1;
    }

    if (readerThread.joinable()) {
        readerThread.join();
    }
}

bool TelephonyClient::sendAction(const std::string& json) {
    if (!connected || clientFd < 0) return false;
    std::lock_guard<std::mutex> lock(sendMutex);

    std::string payload = json;
    if (payload.empty() || payload.back() != '\n') {
        payload.push_back('\n');
    }

    ssize_t ret = write(clientFd, payload.c_str(), payload.length());
    return ret > 0;
}

bool TelephonyClient::dial(const std::string& number) {
    std::ostringstream oss;
    oss << "{\"action\": \"dial\", \"number\": \"" << number << "\"}";
    return sendAction(oss.str());
}

bool TelephonyClient::answer() {
    return sendAction("{\"action\": \"answer\"}");
}

bool TelephonyClient::hangup() {
    return sendAction("{\"action\": \"hangup\"}");
}

bool TelephonyClient::sendSms(const std::string& recipient, const std::string& text) {
    std::ostringstream oss;
    oss << "{\"action\": \"send_sms\", \"recipient\": \"" << recipient
        << "\", \"text\": \"" << text << "\"}";
    return sendAction(oss.str());
}

bool TelephonyClient::sendUssd(const std::string& code) {
    std::ostringstream oss;
    oss << "{\"action\": \"send_ussd\", \"code\": \"" << code << "\"}";
    return sendAction(oss.str());
}

bool TelephonyClient::sendStkResponse(bool ok, const std::string& text) {
    std::ostringstream oss;
    oss << "{\"action\": \"stk_response\", \"status\": \"" << (ok ? "ok" : "cancel")
        << "\", \"text\": \"" << text << "\"}";
    return sendAction(oss.str());
}

static std::string extractField(const std::string& json, const std::string& field) {
    std::string key = "\"" + field + "\"";
    size_t kPos = json.find(key);
    if (kPos == std::string::npos) return "";

    size_t colon = json.find(':', kPos + key.length());
    if (colon == std::string::npos) return "";

    size_t start = json.find_first_not_of(" \t", colon + 1);
    if (start == std::string::npos) return "";

    if (json[start] == '"') {
        size_t end = json.find('"', start + 1);
        if (end != std::string::npos) {
            return json.substr(start + 1, end - start - 1);
        }
    } else {
        size_t end = json.find_first_of(",} \t\r\n", start);
        return json.substr(start, end - start);
    }
    return "";
}

void TelephonyClient::dispatchEvent(const std::string& eventJson) {
    std::string event = extractField(eventJson, "event");
    if (event.empty()) return;

    if (event == "incoming_call" && handlers.onIncomingCall) {
        std::string num = extractField(eventJson, "number");
        std::string name = extractField(eventJson, "name");
        handlers.onIncomingCall(num, name);
    } else if (event == "call_connected" && handlers.onCallConnected) {
        std::string num = extractField(eventJson, "number");
        handlers.onCallConnected(num);
    } else if (event == "call_ended" && handlers.onCallEnded) {
        std::string reason = extractField(eventJson, "reason");
        handlers.onCallEnded(reason);
    } else if (event == "sms_received" && handlers.onSmsReceived) {
        std::string sender = extractField(eventJson, "sender");
        std::string text = extractField(eventJson, "text");
        std::string flashStr = extractField(eventJson, "flash");
        handlers.onSmsReceived(sender, text, flashStr == "true");
    } else if (event == "ussd_response" && handlers.onUssdResponse) {
        std::string msg = extractField(eventJson, "message");
        std::string sessStr = extractField(eventJson, "session_active");
        handlers.onUssdResponse(msg, sessStr == "true");
    } else if (event == "stk_prompt" && handlers.onStkPrompt) {
        std::string cmd = extractField(eventJson, "cmd");
        std::string title = extractField(eventJson, "title");
        std::string text = extractField(eventJson, "text");
        std::string pinStr = extractField(eventJson, "is_pin");
        handlers.onStkPrompt(cmd, title, text, pinStr == "true");
    } else if (event == "signal_update" && handlers.onSignalUpdate) {
        std::string barsStr = extractField(eventJson, "bars");
        std::string csqStr = extractField(eventJson, "csq");
        std::string carrier = extractField(eventJson, "carrier");
        int bars = barsStr.empty() ? 0 : std::stoi(barsStr);
        int csq = csqStr.empty() ? 0 : std::stoi(csqStr);
        handlers.onSignalUpdate(bars, csq, carrier);
    }
}

void TelephonyClient::readerLoop() {
    std::string buffer;
    char chunk[256];

    while (running && connected) {
        ssize_t bytes = read(clientFd, chunk, sizeof(chunk));
        if (bytes <= 0) {
            connected = false;
            break;
        }

        buffer.append(chunk, bytes);
        size_t newlinePos;
        while ((newlinePos = buffer.find('\n')) != std::string::npos) {
            std::string line = buffer.substr(0, newlinePos);
            buffer.erase(0, newlinePos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();

            if (!line.empty()) {
                dispatchEvent(line);
            }
        }
    }
}
