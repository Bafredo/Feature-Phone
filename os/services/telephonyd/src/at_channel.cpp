#include "at_channel.h"
#include <iostream>

AtChannel::AtChannel(std::shared_ptr<ISerialDevice> device)
    : device(device) {}

AtChannel::~AtChannel() {
    stop();
}

bool AtChannel::start() {
    if (running) return true;
    if (!device->isOpen() && !device->open()) {
        return false;
    }

    running = true;
    readerThread = std::thread(&AtChannel::readerLoop, this);
    return true;
}

void AtChannel::stop() {
    if (!running) return;
    running = false;
    if (readerThread.joinable()) {
        readerThread.join();
    }
    device->close();
}

bool AtChannel::isFinalResponse(const std::string& line, bool& success) {
    if (line == "OK") {
        success = true;
        return true;
    }
    if (line == "ERROR" || line == "NO CARRIER" || line == "BUSY" || line == "NO DIALTONE" || line.rfind("+CME ERROR:", 0) == 0 || line.rfind("+CMS ERROR:", 0) == 0) {
        success = false;
        return true;
    }
    return false;
}

AtResponse AtChannel::sendCommand(const std::string& cmd, int timeoutMs) {
    std::unique_lock<std::mutex> lock(cmdMutex);

    awaitingResponse = true;
    currentResponse = AtResponse();

    // Send command with CR LF
    std::string fullCmd = cmd + "\r\n";
    device->write(fullCmd);

    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    bool received = cmdCv.wait_until(lock, deadline, [&] { return !awaitingResponse; });

    if (!received) {
        std::cerr << "[ATChannel] Timeout waiting for response to: " << cmd << std::endl;
        awaitingResponse = false;
        currentResponse.success = false;
        currentResponse.finalStatus = "TIMEOUT";
    }

    return currentResponse;
}

void AtChannel::readerLoop() {
    while (running) {
        std::string line = device->readLine(200);
        if (line.empty()) continue;

        // Check if this line is a URC
        bool isUrc = (line == "RING" ||
                      line.rfind("+CLIP:", 0) == 0 ||
                      line.rfind("+CMTI:", 0) == 0 ||
                      line.rfind("+CUSD:", 0) == 0 ||
                      line.rfind("+STKPCI:", 0) == 0 ||
                      line.rfind("+CSQ:", 0) == 0 ||
                      line.rfind("+CREG:", 0) == 0 ||
                      line == "NO CARRIER" ||
                      line == "BUSY");

        if (isUrc) {
            std::cout << "[ATChannel URC] " << line << std::endl;
            if (urcCallback) {
                urcCallback(line);
            }
            // "NO CARRIER" and "BUSY" may also terminate an active dialing command
            if (line == "NO CARRIER" || line == "BUSY") {
                std::lock_guard<std::mutex> lock(cmdMutex);
                if (awaitingResponse) {
                    currentResponse.finalStatus = line;
                    currentResponse.success = false;
                    awaitingResponse = false;
                    cmdCv.notify_one();
                }
            }
            continue;
        }

        // Process response for pending command
        std::lock_guard<std::mutex> lock(cmdMutex);
        if (awaitingResponse) {
            bool success = false;
            if (isFinalResponse(line, success)) {
                currentResponse.finalStatus = line;
                currentResponse.success = success;
                awaitingResponse = false;
                cmdCv.notify_one();
            } else {
                currentResponse.lines.push_back(line);
            }
        } else {
            // Unsolicited line not caught above
            if (urcCallback) {
                urcCallback(line);
            }
        }
    }
}
