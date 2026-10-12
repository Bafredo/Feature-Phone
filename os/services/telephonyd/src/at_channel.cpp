#include "at_channel.h"
#include <chrono>

AtChannel::AtChannel(std::shared_ptr<ISerialDevice> d) : device(std::move(d)) {}
AtChannel::~AtChannel() {
    stop();
}
bool AtChannel::start() {
    if (running)
        return true;
    if (!device->isOpen() && !device->open())
        return false;
    running = true;
    readerThread = std::thread(&AtChannel::readerLoop, this);
    return true;
}
void AtChannel::stop() {
    running = false;
    responseCv.notify_all();
    if (readerThread.joinable())
        readerThread.join();
    std::lock_guard<std::mutex> serial(transactionMutex);
    device->close();
}
AtResponse AtChannel::transact(const std::string &bytes, int timeoutMs, bool prompt) {
    std::unique_lock<std::mutex> lock(responseMutex);
    if (!running || poisoned)
        return {false, {}, poisoned ? "CHANNEL_UNSYNCHRONIZED" : "OFFLINE"};
    awaiting = true;
    wantPrompt = prompt;
    response = {};
    expectedPrefix.clear();
    if (bytes.rfind("AT+", 0) == 0) {
        size_t end = bytes.find_first_of("=?\r", 3);
        expectedPrefix = "+" + bytes.substr(3, end - 3) + ":";
    }
    lock.unlock();
    if (device->write(bytes) != static_cast<ssize_t>(bytes.size())) {
        lock.lock();
        awaiting = false;
        poisoned = true;
        return {false, {}, "WRITE_FAILED"};
    }
    lock.lock();
    if (!responseCv.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                             [&] { return !awaiting || !running; })) {
        awaiting = false;
        poisoned = true;
        return {false, {}, "TIMEOUT"};
    }
    if (!running)
        return {false, {}, "OFFLINE"};
    return response;
}
AtResponse AtChannel::sendCommand(const std::string &cmd, int timeoutMs) {
    std::lock_guard<std::mutex> serial(transactionMutex);
    if (cmd.find_first_of("\r\n\x1a") != std::string::npos)
        return {false, {}, "INVALID_COMMAND"};
    return transact(cmd + "\r", timeoutMs);
}
AtResponse AtChannel::sendSms(const std::string &recipient, const std::string &body,
                              int timeoutMs) {
    std::lock_guard<std::mutex> serial(transactionMutex);
    auto ready = transact("AT+CMGS=\"" + recipient + "\"\r", 3000, true);
    if (!ready.success)
        return ready;
    return transact(body + "\x1a", timeoutMs);
}
AtResponse AtChannel::sendPdu(const std::string &hex, int length, int timeoutMs) {
    std::lock_guard<std::mutex> serial(transactionMutex);
    auto prompt = transact("AT+CMGS=" + std::to_string(length) + "\r", 3000, true);
    if (!prompt.success)
        return prompt;
    return transact(hex + "\x1a", timeoutMs);
}
void AtChannel::readerLoop() {
    while (running) {
        auto line = device->readLine(100);
        if (line.empty())
            continue;
        bool notify = false;
        bool urc = false;
        {
            std::lock_guard<std::mutex> lock(responseMutex);
            bool final = line == "OK" || line == "ERROR" || line == "NO CARRIER" ||
                         line == "BUSY" || line == "NO DIALTONE" ||
                         line.rfind("+CME ERROR:", 0) == 0 || line.rfind("+CMS ERROR:", 0) == 0;
            urc = line == "RING" || line == "NO CARRIER" || line == "BUSY" ||
                  line.rfind("+CLIP:", 0) == 0 || line.rfind("+CMTI:", 0) == 0 ||
                  line.rfind("+CUSD:", 0) == 0 || line.rfind("+STKPCI:", 0) == 0;
            if (awaiting && wantPrompt && line[0] == '>') {
                response.success = true;
                response.finalStatus = "PROMPT";
                awaiting = false;
                notify = true;
            } else if (awaiting && final) {
                response.success = line == "OK";
                response.finalStatus = line;
                awaiting = false;
                notify = true;
            } else if (awaiting && !urc) {
                if (response.lines.size() < 256)
                    response.lines.push_back(line);
                else {
                    response.finalStatus = "RESPONSE_LIMIT";
                    awaiting = false;
                    notify = true;
                    poisoned = true;
                }
            } else if (!final && !awaiting)
                urc = true;
        }
        if (notify)
            responseCv.notify_one();
        if (urc && urcCallback)
            urcCallback(line); // Never hold the response lock across callbacks.
    }
}
