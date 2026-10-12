#include "telephony_engine.h"
#include "../../../common/sms_codec.h"
#include <ctime>
#include <iostream>
#include <sstream>

using phone::Json;
namespace {
std::vector<std::string> csv(const std::string &input) {
    std::vector<std::string> out;
    std::string field;
    bool quoted = false;
    for (char c : input) {
        if (c == '"')
            quoted = !quoted;
        else if (c == ',' && !quoted) {
            out.push_back(field);
            field.clear();
        } else
            field += c;
    }
    out.push_back(field);
    for (auto &s : out) {
        size_t p = s.find_first_not_of(" \t");
        s = p == std::string::npos ? "" : s.substr(p);
    }
    return out;
}
void boundedAppend(Json &list, const Json &item) {
    if (list.type != Json::Array)
        throw std::runtime_error("invalid collection");
    if (list.array.size() >= 500) {
        auto removable = std::find_if(list.array.begin(), list.array.end(), [](const Json &m) {
            return !m.at("unread").flag() && m.at("status").str() != "receiving" &&
                   m.at("status").str() != "pending" && m.at("status").str() != "unknown";
        });
        if (removable == list.array.end())
            throw std::runtime_error("History full; read or delete old messages");
        list.array.erase(removable);
    }
    list.array.push_back(item);
}
} // namespace
TelephonyEngine::TelephonyEngine(std::shared_ptr<AtChannel> a, std::shared_ptr<IpcServer> i, bool m)
    : at(std::move(a)), ipc(std::move(i)), mock(m) {}
TelephonyEngine::~TelephonyEngine() {
    stop();
}
bool TelephonyEngine::init() {
    at->setUrcCallback([this](const std::string &s) { enqueue({s, -1, true}); });
    return at->start();
}
bool TelephonyEngine::start() {
    ipc->setActionHandler([this](const std::string &s, int fd) { enqueue({s, fd, false}); });
    if (!ipc->start())
        return false;
    running = true;
    worker = std::thread(&TelephonyEngine::loop, this);
    return true;
}
void TelephonyEngine::stop() {
    running = false;
    cv.notify_all();
    at->stop();
    if (worker.joinable())
        worker.join();
    ipc->stop();
}
void TelephonyEngine::enqueue(Task task) {
    std::lock_guard<std::mutex> lock(mutex);
    if (tasks.size() >= 128) {
        overflow = true;
        return;
    }
    tasks.push_back(std::move(task));
    cv.notify_one();
}
void TelephonyEngine::publish(const Json &ev) {
    ipc->broadcastEvent(ev.dump());
}
Json TelephonyEngine::snapshot() {
    auto ev = phone::event("state");
    ev["ready"] = ready;
    ev["sms_ready"] = smsConfigured && ready;
    ev["simulation"] = mock;
    ev["sim"] = simState;
    ev["call_state"] = callState;
    ev["number"] = number;
    ev["connected_at"] = connectedAt;
    ev["bars"] = bars;
    ev["csq"] = csq;
    ev["carrier"] = carrier;
    ev["stk_supported"] = stkSupported;
    ev["storage_error"] = store.health();
    return ev;
}
void TelephonyEngine::status() {
    auto pin = at->sendCommand("AT+CPIN?", 1000);
    simState = "unavailable";
    for (const auto &l : pin.lines)
        if (l.rfind("+CPIN:", 0) == 0)
            simState = l.substr(7);
    auto reg = at->sendCommand("AT+CREG?", 1000);
    if (simState == "READY" && !smsConfigured)
        smsConfigured = at->sendCommand("AT+CMGF=0", 1000).success &&
                        at->sendCommand("AT+CNMI=2,1,0,0,0", 1000).success;
    ready = false;
    for (const auto &l : reg.lines) {
        int a = 0, b = 0;
        if (sscanf(l.c_str(), "+CREG: %d,%d", &a, &b) == 2)
            ready = configured && pin.success && simState == "READY" && (b == 1 || b == 5);
    }
    auto signal = at->sendCommand("AT+CSQ", 1000);
    csq = 99;
    for (const auto &l : signal.lines)
        sscanf(l.c_str(), "+CSQ: %d,", &csq);
    bars = csq == 99 ? 0 : csq < 2 ? 0 : csq < 10 ? 1 : csq < 15 ? 2 : csq < 20 ? 3 : 4;
    auto cops = at->sendCommand("AT+COPS?", 1000);
    for (const auto &l : cops.lines) {
        auto fields = csv(l.substr(l.find(':') + 1));
        if (fields.size() > 2)
            carrier = fields[2];
    }
    callPoll(true);
    publish(snapshot());
}
void TelephonyEngine::callPoll(bool force) {
    if (callState == "idle" && !force)
        return;
    auto result = at->sendCommand("AT+CLCC", 1000);
    if (!result.success)
        return;
    bool found = false;
    for (const auto &l : result.lines)
        if (l.rfind("+CLCC:", 0) == 0) {
            auto f = csv(l.substr(6));
            if (f.size() < 3)
                continue;
            found = true;
            if (f.size() > 5 && !f[5].empty())
                number = f[5];
            incomingCall = f[1] == "1";
            if (f[2] == "0" && callState != "active") {
                callState = "active";
                connectedAt = phone::nowMs();
                auto previous = store.read("call_session", Json::obj());
                std::ifstream boot("/proc/sys/kernel/random/boot_id");
                std::string bootId;
                boot >> bootId;
                if (previous.at("number").str() == number &&
                    previous.at("boot_id").str() == bootId &&
                    previous.at("connected_at").integer() > 0 &&
                    previous.at("connected_at").integer() < connectedAt)
                    connectedAt = previous.at("connected_at").integer();
                auto session = Json::obj();
                session["number"] = number;
                session["boot_id"] = bootId;
                session["connected_at"] = connectedAt;
                store.write("call_session", session);
                auto e = phone::event("call_connected");
                e["number"] = number;
                e["connected_at"] = connectedAt;
                publish(e);
            } else if (f[2] == "4" || f[2] == "5") {
                if (callState != "incoming") {
                    callState = "incoming";
                    auto e = phone::event("incoming_call");
                    e["number"] = number;
                    e["name"] = "";
                    publish(e);
                }
            } else if (f[2] == "2" || f[2] == "3")
                callState = "dialing";
        }
    if (!found && callState != "idle")
        onUrc("NO CARRIER");
}
bool TelephonyEngine::ingestPdu(const std::string &hex) {
    try {
        auto decoded = phone::sms::decode(hex);
        auto pduId = phone::sms::fingerprint(hex);
        bool added = false;
        std::string body;
        if (!store.update("messages", [&](Json &list) {
                for (const auto &message : list.array) {
                    if (message.at("id").str() == "pdu:" + pduId)
                        return;
                    for (const auto &seen : message.at("pdu_ids").array)
                        if (seen.str() == pduId)
                            return;
                }
                auto record = Json::obj();
                record["id"] = "pdu:" + pduId;
                record["number"] = decoded.sender;
                record["text"] = decoded.text;
                record["incoming"] = true;
                record["unread"] = true;
                record["status"] = "received";
                record["time"] = int64_t(std::time(nullptr));
                record["sim_time"] = decoded.stamp;
                record["flash"] = decoded.flash;
                if (decoded.total == 1) {
                    boundedAppend(list, record);
                    added = true;
                    body = decoded.text;
                    return;
                }
                auto group = decoded.sender + ":" + std::to_string(decoded.reference) + ":" +
                             std::to_string(decoded.total);
                auto found = std::find_if(list.array.begin(), list.array.end(), [&](const Json &m) {
                    return m.at("group").str() == group && m.at("status").str() == "receiving" &&
                           int64_t(std::time(nullptr)) - m.at("time").integer() < 86400;
                });
                if (found == list.array.end()) {
                    record["id"] = "concat:" + pduId;
                    record["group"] = group;
                    record["parts"] = Json::obj();
                    record["pdu_ids"] = Json::list();
                    record["unread"] = false;
                    record["status"] = "receiving";
                    record["text"] = "Waiting for message parts";
                    boundedAppend(list, record);
                    found = list.array.end() - 1;
                }
                auto key = std::to_string(decoded.part);
                auto existing = found->at("parts").at(key);
                if (existing.type == Json::String && existing.str() != decoded.text)
                    throw std::runtime_error(
                        "Conflicting multipart reference; message retained on SIM");
                (*found)["parts"][key] = decoded.text;
                (*found)["pdu_ids"].array.push_back(pduId);
                if (int(found->at("parts").object.size()) == decoded.total) {
                    for (int i = 1; i <= decoded.total; ++i) {
                        auto part = found->at("parts").at(std::to_string(i));
                        if (part.type != Json::String)
                            return;
                        body += part.str();
                    }
                    (*found)["text"] = body;
                    (*found)["status"] = "received";
                    (*found)["unread"] = true;
                    added = true;
                }
            }))
            throw std::runtime_error(store.error);
        if (added) {
            auto e = phone::event("sms_received");
            e["sender"] = decoded.sender;
            e["text"] = body;
            e["flash"] = decoded.flash;
            publish(e);
        }
        return true;
    } catch (const std::exception &e) {
        auto error = phone::event("service_error");
        error["message"] = std::string("SMS retained on SIM: ") + e.what();
        publish(error);
        return false;
    }
}
void TelephonyEngine::readSms(int index) {
    auto res = at->sendCommand("AT+CMGR=" + std::to_string(index), 3000);
    if (res.success && res.lines.size() > 1 && ingestPdu(res.lines[1]))
        at->sendCommand("AT+CMGD=" + std::to_string(index), 1000);
}
void TelephonyEngine::onUrc(const std::string &line) {
    if (line == "RING") {
        if (callState == "idle") {
            incomingCall = true;
            callState = "incoming";
            number = "Unknown";
            auto e = phone::event("incoming_call");
            e["number"] = number;
            e["name"] = "";
            publish(e);
        }
    } else if (line.rfind("+CLIP:", 0) == 0) {
        auto f = csv(line.substr(6));
        if (!f.empty())
            number = f[0];
        auto e = phone::event("incoming_call");
        e["number"] = number;
        e["name"] = "";
        publish(e);
    } else if (line == "NO CARRIER" || line == "BUSY") {
        if (callState != "idle") {
            auto log = Json::obj();
            log["number"] = number;
            log["time"] = int64_t(std::time(nullptr));
            log["unread"] = callState == "incoming";
            log["type"] = callState == "incoming" ? "missed"
                          : incomingCall          ? "incoming"
                                                  : "outgoing";
            store.update("calls", [&](Json &list) { boundedAppend(list, log); });
        }
        callState = "idle";
        number.clear();
        connectedAt = 0;
        store.write("call_session", Json::obj());
        auto e = phone::event("call_ended");
        e["reason"] = line == "BUSY" ? "busy" : "ended";
        publish(e);
        publish(snapshot());
    } else if (line.rfind("+CMTI:", 0) == 0) {
        auto f = csv(line.substr(6));
        if (f.size() > 1) {
            try {
                int i = std::stoi(f[1]);
                if (i >= 0 && i <= 65535)
                    readSms(i);
            } catch (const std::exception &) {
            }
        }
    } else if (line.rfind("+CUSD:", 0) == 0) {
        auto f = csv(line.substr(6));
        if (f.size() > 1) {
            ussdActive = f[0] == "1";
            auto e = phone::event("ussd_response");
            e["message"] = f.size() > 2 && f[2] == "72"
                               ? phone::sms::decodeUcs(phone::sms::unhex(f[1]))
                               : f[1];
            e["session_active"] = ussdActive;
            publish(e);
        }
    } else if (stkSupported && line.rfind("+STKPCI:", 0) == 0) {
        StkPrompt prompt;
        if (!stk.parseProactiveCommand(line, prompt)) {
            at->sendCommand("AT+STKTRS=\"30\"", 1000);
            auto e = phone::event("service_error");
            e["message"] = "SIM command or alphabet unavailable";
            publish(e);
            return;
        }
        if (prompt.type == StkCommandType::END) {
            stkSession.clear();
            stkExpires = 0;
            publish(phone::event("stk_end"));
        } else if (prompt.type == StkCommandType::ITEM) {
            auto item = Json::obj();
            item["id"] = prompt.itemId;
            item["text"] = prompt.text;
            if (stkItems.array.size() < 32)
                stkItems.array.push_back(item);
            if (int(stkItems.array.size()) == stkPrompt.total) {
                if (stkPrompt.type == StkCommandType::SET_UP_MENU) {
                    at->sendCommand(stk.buildTerminalResponse(0, true), 1000);
                } else
                    publishStk();
            }
        } else {
            stkPrompt = prompt;
            stkSession = std::to_string(phone::nowMs());
            stkExpires = phone::nowMs() + 120000;
            stkItems = Json::list();
            if (prompt.type != StkCommandType::SET_UP_MENU &&
                prompt.type != StkCommandType::SELECT_ITEM)
                publishStk();
        }
    }
}
void TelephonyEngine::publishStk() {
    auto e = phone::event("stk_prompt");
    e["session"] = stkSession;
    e["cmd"] = stkPrompt.type == StkCommandType::GET_INPUT     ? "get_input"
               : stkPrompt.type == StkCommandType::SELECT_ITEM ? "select_item"
                                                               : "display_text";
    e["title"] = stkPrompt.title;
    e["text"] = stkPrompt.text;
    e["is_pin"] = stkPrompt.isPin;
    e["numeric"] = stkPrompt.numeric;
    e["min"] = stkPrompt.minLength;
    e["max"] = stkPrompt.maxLength;
    e["items"] = stkItems;
    publish(e);
}
void TelephonyEngine::action(const std::string &text, int fd) {
    Json req;
    auto reply = phone::event("result");
    reply["ok"] = false;
    try {
        req = Json::parse(text, 16384);
        if (req.type != Json::Object || req.at("version").integer() != 1 ||
            req.at("id").type != Json::String || req.at("id").str().size() > 96)
            throw std::runtime_error("invalid protocol version or request id");
        auto id = req.at("id").str();
        reply["id"] = id;
        auto act = req.at("action").str();
        reply["action"] = act;
        if (act == "get_state") {
            ipc->sendTo(fd, snapshot().dump());
            if (!stkSession.empty() && stkPrompt.type != StkCommandType::SET_UP_MENU)
                publishStk();
            reply["ok"] = true;
        } else if (act == "dial" || act == "answer" || act == "hangup") {
            AtResponse res;
            if (act == "dial") {
                auto num = req.at("number").str();
                if (!phone::validNumber(num))
                    throw std::runtime_error("invalid number");
                if (!ready)
                    throw std::runtime_error("SIM or network unavailable");
                if (callState != "idle")
                    throw std::runtime_error("call already in progress");
                number = num;
                incomingCall = false;
                callState = "dialing";
                res = at->sendCommand("ATD" + number + ";", 5000);
                if (!res.success)
                    callState = "idle";
            } else if (act == "answer") {
                if (callState != "incoming")
                    throw std::runtime_error("no incoming call");
                incomingCall = true;
                res = at->sendCommand("ATA", 3000);
            } else {
                res = at->sendCommand("ATH", 3000);
                if (res.success)
                    onUrc("NO CARRIER");
            }
            reply["ok"] = res.success;
            reply["error"] = res.success ? "" : res.finalStatus;
            publish(snapshot());
        } else if (act == "unlock_sim") {
            auto pin = req.at("pin").str();
            if (pin.size() < 4 || pin.size() > 8 ||
                pin.find_first_not_of("0123456789") != std::string::npos)
                throw std::runtime_error("SIM PIN must contain 4 to 8 digits");
            if (simState != "SIM PIN")
                throw std::runtime_error("SIM is not requesting a PIN");
            auto res = at->sendCommand("AT+CPIN=\"" + pin + "\"", 5000);
            std::fill(pin.begin(), pin.end(), '\0');
            reply["ok"] = res.success;
            reply["error"] = res.success ? "" : res.finalStatus;
            status();
        } else if (act == "send_sms") {
            auto num = req.at("recipient").str(), body = req.at("text").str();
            auto parts = phone::sms::encode(num, body, uint16_t(std::hash<std::string>{}(id)));
            if (!ready)
                throw std::runtime_error("SIM or network unavailable");
            if (!smsConfigured)
                throw std::runtime_error("Modem SMS setup unavailable");
            auto message = Json::obj();
            message["id"] = id;
            message["number"] = num;
            message["text"] = body;
            message["incoming"] = false;
            message["unread"] = false;
            message["status"] = "pending";
            message["time"] = int64_t(std::time(nullptr));
            if (!store.update("messages", [&](Json &list) {
                    for (const auto &m : list.array)
                        if (m.at("id").str() == id)
                            throw std::runtime_error(
                                "duplicate submission; inspect existing message");
                    boundedAppend(list, message);
                }))
                throw std::runtime_error(store.error);
            reply["submission_started"] = true;
            AtResponse res;
            int submitted = 0;
            for (const auto &part : parts) {
                res = at->sendPdu(part.pdu, part.length);
                if (!res.success)
                    break;
                ++submitted;
                if (!store.update("messages", [&](Json &list) {
                        for (auto &m : list.array)
                            if (m.at("id").str() == id) {
                                m["segments"] = int(parts.size());
                                m["submitted"] = submitted;
                            }
                    }))
                    throw std::runtime_error("Submission uncertain: " + store.error);
            }
            std::string state =
                res.success ? "sent"
                : (res.finalStatus == "TIMEOUT" || res.finalStatus == "WRITE_FAILED" ||
                   res.finalStatus == "OFFLINE")
                    ? "unknown"
                : submitted > 0 ? "partial"
                                : "failed";
            if (!store.update("messages", [&](Json &list) {
                    for (auto &m : list.array)
                        if (m.at("id").str() == id)
                            m["status"] = state;
                }))
                throw std::runtime_error("submission completed; storage error: " + store.error);
            reply["ok"] = res.success;
            reply["segments"] = int(parts.size());
            reply["submitted"] = submitted;
            reply["status"] = state;
            reply["error"] = res.success ? "" : res.finalStatus;
        } else if (act == "send_ussd") {
            auto code = req.at("code").str();
            if (!phone::validNumber(code))
                throw std::runtime_error("invalid USSD response");
            auto res = at->sendCommand("AT+CUSD=1,\"" + code + "\",15", 5000);
            reply["ok"] = res.success;
            reply["error"] = res.success ? "" : res.finalStatus;
        } else if (act == "cancel_ussd") {
            auto res = at->sendCommand("AT+CUSD=2", 1000);
            reply["ok"] = res.success;
            if (res.success) {
                ussdActive = false;
                publish(phone::event("ussd_end"));
            }
        } else if (act == "get_stk_menu") {
            if (!stkSupported)
                throw std::runtime_error("SIM Toolkit unavailable");
            auto res = at->sendCommand("AT+STKMENU?", 2000);
            if (!res.success)
                throw std::runtime_error(res.finalStatus);
            auto list = Json::list();
            for (const auto &line : res.lines)
                if (line.rfind("+STKMENU:", 0) == 0) {
                    auto f = csv(line.substr(9));
                    if (f.size() > 2) {
                        auto item = Json::obj();
                        item["id"] = std::stoi(f[1]);
                        item["text"] = StkEngine::decodeAlpha(f[2]);
                        list.array.push_back(item);
                    }
                }
            stkItems = list;
            reply["items"] = list;
            reply["ok"] = true;
        } else if (act == "stk_select") {
            if (!stkSupported)
                throw std::runtime_error("SIM Toolkit unavailable");
            int item = int(req.at("item").integer());
            bool found = false;
            for (const auto &i : stkItems.array)
                if (i.at("id").integer() == item)
                    found = true;
            if (!found)
                throw std::runtime_error("SIM menu item expired");
            auto res = at->sendCommand(
                "AT+STKENVS=\"D3\",\"" + phone::sms::hex({uint8_t(item)}) + "\"", 3000);
            reply["ok"] = res.success;
            reply["error"] = res.success ? "" : res.finalStatus;
        } else if (act == "stk_response") {
            if (!stkSupported || stkSession.empty() || req.at("session").str() != stkSession ||
                phone::nowMs() > stkExpires)
                throw std::runtime_error("SIM session expired");
            bool success = req.at("status").str() == "ok";
            std::string command;
            if (!success)
                command = stk.buildTerminalResponse(0, false);
            else if (stkPrompt.type == StkCommandType::SELECT_ITEM) {
                int item = int(req.at("item").integer());
                bool found = false;
                for (const auto &i : stkItems.array)
                    if (i.at("id").integer() == item)
                        found = true;
                if (!found)
                    throw std::runtime_error("Invalid SIM item");
                command = "AT+STKTRS=\"00\",\"" + phone::sms::hex({uint8_t(item)}) + "\"";
            } else {
                auto input = req.at("text").str();
                auto length = int(phone::sms::codepoints(input).size());
                if (stkPrompt.type == StkCommandType::GET_INPUT &&
                    (length < stkPrompt.minLength || length > stkPrompt.maxLength ||
                     (stkPrompt.numeric &&
                      input.find_first_not_of("0123456789") != std::string::npos)))
                    throw std::runtime_error("SIM input constraints not satisfied");
                command = stk.buildTerminalResponse(0, true, input);
            }
            auto res = at->sendCommand(command, 3000);
            reply["ok"] = res.success;
            reply["error"] = res.success ? "" : res.finalStatus;
            if (res.success) {
                stkSession.clear();
                stkExpires = 0;
                publish(phone::event("stk_end"));
            }
        } else
            throw std::runtime_error("unsupported action");
    } catch (const std::exception &e) {
        reply["error"] = e.what();
        if (reply.at("submission_started").flag())
            reply["status"] = "unknown";
    }
    ipc->sendTo(fd, reply.dump());
}
void TelephonyEngine::loop() {
    configured = at->sendCommand("AT", 1000).success && at->sendCommand("ATE0", 1000).success;
    if (configured) {
        at->sendCommand("AT+CLIP=1", 1000);
        auto support = at->sendCommand("AT+STKPCIS=?", 1000);
        bool advertised = false;
        for (const auto &line : support.lines)
            if (line.rfind("+STKPCIS:", 0) == 0)
                advertised = true;
        stkSupported = advertised && at->sendCommand("AT+STKPCIS=1", 1000).success;
    }
    // A previous process may have died after submitting; pending never becomes 'sent' by
    // assumption.
    store.update("messages", [](Json &list) {
        for (auto &m : list.array)
            if (m.at("status").str() == "pending")
                m["status"] = "unknown";
    });
    status();
    auto unread = at->sendCommand("AT+CMGL=4", 3000);
    for (size_t i = 0; i + 1 < unread.lines.size(); ++i)
        if (unread.lines[i].rfind("+CMGL:", 0) == 0) {
            int index = -1;
            int messageStatus = -1;
            if (sscanf(unread.lines[i].c_str(), "+CMGL: %d,%d", &index, &messageStatus) == 2 &&
                (messageStatus == 0 || messageStatus == 1) && index >= 0 &&
                ingestPdu(unread.lines[i + 1]))
                at->sendCommand("AT+CMGD=" + std::to_string(index), 1000);
            ++i;
        }
    auto nextStatus = phone::nowMs() + 10000, nextCall = phone::nowMs() + 500;
    while (running) {
        Task task;
        bool have = false;
        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait_for(lock, std::chrono::milliseconds(100),
                        [&] { return !tasks.empty() || !running; });
            if (!tasks.empty()) {
                task = std::move(tasks.front());
                tasks.pop_front();
                have = true;
            }
        }
        if (!running)
            break;
        if (have) {
            try {
                if (task.urc)
                    onUrc(task.text);
                else
                    action(task.text, task.client);
            } catch (const std::exception &) {
                auto e = phone::event("service_error");
                e["message"] = "Malformed modem event ignored";
                publish(e);
            }
        }
        if (overflow.exchange(false)) {
            auto e = phone::event("service_error");
            e["message"] = "event queue overflow; state refresh required";
            publish(e);
            publish(snapshot());
        }
        if (stkExpires && phone::nowMs() > stkExpires) {
            at->sendCommand("AT+STKTRS=\"12\"", 1000);
            stkExpires = 0;
            stkSession.clear();
            publish(phone::event("stk_end"));
        }
        if (phone::nowMs() >= nextCall) {
            callPoll();
            nextCall = phone::nowMs() + 500;
        }
        if (phone::nowMs() >= nextStatus) {
            status();
            nextStatus = phone::nowMs() + 10000;
        }
    }
}
