#include "telephony_engine.h"
#include <iostream>
#include <sstream>
#include <chrono>

TelephonyEngine::TelephonyEngine(std::shared_ptr<AtChannel> atChannel,
                                 std::shared_ptr<IpcServer> ipcServer)
    : at(atChannel), ipc(ipcServer) {}

TelephonyEngine::~TelephonyEngine() {
    stop();
}

bool TelephonyEngine::init() {
    std::cout << "[TelephonyEngine] Initializing SIM800C modem..." << std::endl;

    // Set URC callback
    at->setUrcCallback([this](const std::string& line) {
        onUrc(line);
    });

    if (!at->start()) {
        std::cerr << "[TelephonyEngine] Failed to start AT channel" << std::endl;
        return false;
    }

    // Ping modem
    at->sendCommand("AT", 1000);
    at->sendCommand("ATE0", 1000); // Turn off echo

    // Check SIM Card
    auto cpinRes = at->sendCommand("AT+CPIN?", 2000);
    if (!cpinRes.success) {
        std::cerr << "[TelephonyEngine] Warning: SIM Card not ready or missing" << std::endl;
    }

    // Configure SMS text mode
    at->sendCommand("AT+CMGF=1", 1000);
    at->sendCommand("AT+CNMI=2,1,0,0,0", 1000); // Forward SMS notifications (+CMTI)

    // Enable Calling Line Identification Presentation
    at->sendCommand("AT+CLIP=1", 1000);

    // Enable SIM Application Toolkit (STK / SAT)
    at->sendCommand("AT+STK=1", 1000);

    // Initial signal & network check
    updateSignal();

    auto copsRes = at->sendCommand("AT+COPS?", 2000);
    for (const auto& line : copsRes.lines) {
        size_t q1 = line.find('"');
        if (q1 != std::string::npos) {
            size_t q2 = line.find('"', q1 + 1);
            if (q2 != std::string::npos) {
                carrierName = line.substr(q1 + 1, q2 - q1 - 1);
            }
        }
    }

    std::cout << "[TelephonyEngine] Modem ready. Carrier: " << carrierName
              << ", Signal Bars: " << signalBars << std::endl;
    return true;
}

void TelephonyEngine::start() {
    running = true;
    ipc->start();
    ipc->setActionHandler([this](const std::string& json, int clientFd) {
        handleAction(json, clientFd);
    });

    pollerThread = std::thread(&TelephonyEngine::pollStatusLoop, this);
}

void TelephonyEngine::stop() {
    if (!running) return;
    running = false;
    if (pollerThread.joinable()) {
        pollerThread.join();
    }
    ipc->stop();
    at->stop();
}

static std::string extractJsonField(const std::string& json, const std::string& field) {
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

void TelephonyEngine::handleAction(const std::string& actionJson, int /*clientFd*/) {
    std::string action = extractJsonField(actionJson, "action");
    std::cout << "[TelephonyEngine] Received action: " << action << std::endl;

    if (action == "dial") {
        std::string num = extractJsonField(actionJson, "number");
        dial(num);
    } else if (action == "answer") {
        answer();
    } else if (action == "hangup") {
        hangup();
    } else if (action == "send_sms") {
        std::string recipient = extractJsonField(actionJson, "recipient");
        std::string text = extractJsonField(actionJson, "text");
        sendSms(recipient, text);
    } else if (action == "send_ussd") {
        std::string code = extractJsonField(actionJson, "code");
        sendUssd(code);
    } else if (action == "stk_response") {
        std::string status = extractJsonField(actionJson, "status");
        std::string text = extractJsonField(actionJson, "text");
        sendStkResponse(status == "ok", text);
    }
}

bool TelephonyEngine::dial(const std::string& number) {
    currentNumber = number;
    callState = CallState::OUTGOING_DIALING;
    std::string atd = "ATD" + number + ";";
    auto res = at->sendCommand(atd, 5000);
    if (res.success) {
        callState = CallState::ACTIVE_CALL;
        std::ostringstream oss;
        oss << "{\"event\": \"call_connected\", \"number\": \"" << currentNumber << "\"}";
        ipc->broadcastEvent(oss.str());
        return true;
    } else {
        callState = CallState::IDLE;
        ipc->broadcastEvent("{\"event\": \"call_ended\", \"reason\": \"dial_failed\"}");
        return false;
    }
}

bool TelephonyEngine::answer() {
    auto res = at->sendCommand("ATA", 3000);
    if (res.success) {
        callState = CallState::ACTIVE_CALL;
        std::ostringstream oss;
        oss << "{\"event\": \"call_connected\", \"number\": \"" << currentNumber << "\"}";
        ipc->broadcastEvent(oss.str());
        return true;
    }
    return false;
}

bool TelephonyEngine::hangup() {
    auto res = at->sendCommand("ATH", 2000);
    callState = CallState::IDLE;
    currentNumber.clear();
    ipc->broadcastEvent("{\"event\": \"call_ended\", \"reason\": \"local_hangup\"}");
    return res.success;
}

bool TelephonyEngine::sendSms(const std::string& recipient, const std::string& text) {
    std::string cmgs = "AT+CMGS=\"" + recipient + "\"";
    // SIM800 expects text followed by 0x1A (Ctrl+Z)
    at->sendCommand(cmgs, 1000);
    std::string body = text + "\x1A";
    auto res = at->sendCommand(body, 5000);
    return res.success;
}

bool TelephonyEngine::sendUssd(const std::string& ussdCode) {
    std::string cusd = "AT+CUSD=1,\"" + ussdCode + "\",15";
    auto res = at->sendCommand(cusd, 5000);
    return res.success;
}

bool TelephonyEngine::sendStkResponse(bool ok, const std::string& text) {
    std::string stktr = stk.buildTerminalResponse(1, ok, text);
    auto res = at->sendCommand(stktr, 3000);
    return res.success;
}

void TelephonyEngine::onUrc(const std::string& line) {
    if (line == "RING") {
        if (callState != CallState::INCOMING_RINGING) {
            callState = CallState::INCOMING_RINGING;
        }
    } else if (line.rfind("+CLIP:", 0) == 0) {
        // Format: +CLIP: "+1234567890",145,"",0,"",0
        size_t q1 = line.find('"');
        if (q1 != std::string::npos) {
            size_t q2 = line.find('"', q1 + 1);
            if (q2 != std::string::npos) {
                currentNumber = line.substr(q1 + 1, q2 - q1 - 1);
            }
        }
        std::ostringstream oss;
        oss << "{\"event\": \"incoming_call\", \"number\": \"" << currentNumber << "\", \"name\": \"\"}";
        ipc->broadcastEvent(oss.str());
    } else if (line == "NO CARRIER" || line == "BUSY") {
        callState = CallState::IDLE;
        currentNumber.clear();
        std::ostringstream oss;
        oss << "{\"event\": \"call_ended\", \"reason\": \"" << (line == "BUSY" ? "busy" : "remote_hangup") << "\"}";
        ipc->broadcastEvent(oss.str());
    } else if (line.rfind("+CMTI:", 0) == 0) {
        // New SMS arrival indication
        // Broadcast notification to UI
        std::ostringstream oss;
        oss << "{\"event\": \"sms_received\", \"sender\": \"Unknown\", \"text\": \"New Message\", \"flash\": false}";
        ipc->broadcastEvent(oss.str());
    } else if (line.rfind("+CUSD:", 0) == 0) {
        // USSD response: +CUSD: <m>,"<str>",<dcs>
        size_t q1 = line.find('"');
        if (q1 != std::string::npos) {
            size_t q2 = line.find('"', q1 + 1);
            if (q2 != std::string::npos) {
                std::string msg = line.substr(q1 + 1, q2 - q1 - 1);
                std::ostringstream oss;
                oss << "{\"event\": \"ussd_response\", \"message\": \"" << msg << "\", \"session_active\": true}";
                ipc->broadcastEvent(oss.str());
            }
        }
    } else if (line.rfind("+STKPCI:", 0) == 0) {
        StkPrompt prompt;
        if (stk.parseProactiveCommand(line, prompt)) {
            std::ostringstream oss;
            std::string cmdName = (prompt.type == StkCommandType::GET_INPUT) ? "get_input" : "display_text";
            oss << "{\"event\": \"stk_prompt\", \"cmd\": \"" << cmdName
                << "\", \"title\": \"" << prompt.title
                << "\", \"text\": \"" << prompt.text
                << "\", \"is_pin\": " << (prompt.isPin ? "true" : "false") << "}";
            ipc->broadcastEvent(oss.str());
        }
    }
}

void TelephonyEngine::updateSignal() {
    auto res = at->sendCommand("AT+CSQ", 2000);
    for (const auto& line : res.lines) {
        if (line.rfind("+CSQ:", 0) == 0) {
            int rssi = 0;
            if (sscanf(line.c_str(), "+CSQ: %d,", &rssi) == 1) {
                csqRssi = rssi;
                if (rssi == 99 || rssi == 0) signalBars = 0;
                else if (rssi < 10) signalBars = 1;
                else if (rssi < 15) signalBars = 2;
                else if (rssi < 20) signalBars = 3;
                else signalBars = 4;

                std::ostringstream oss;
                oss << "{\"event\": \"signal_update\", \"bars\": " << signalBars
                    << ", \"csq\": " << csqRssi
                    << ", \"carrier\": \"" << carrierName << "\"}";
                ipc->broadcastEvent(oss.str());
            }
        }
    }
}

void TelephonyEngine::pollStatusLoop() {
    int counter = 0;
    while (running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        counter++;
        if (counter >= 10) {
            counter = 0;
            updateSignal();
        }
    }
}
