#include "../common/process.h"
#include "../common/sms_codec.h"
#include "../common/store.h"
#include "../common/wifi_text.h"
#include "../launcher/apps/calculator/calculator_app.h"
#include "../launcher/include/app_manager.h"
#include "../launcher/include/interrupt_manager.h"
#include "../launcher/include/t9_engine.h"
#include "../services/telephonyd/include/at_channel.h"
#include "../services/telephonyd/include/stk_engine.h"
#include "../services/wifid/include/wifi_manager.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <sys/wait.h>
using phone::Json;
static void fails(const std::function<void()> &action) {
    bool threw = false;
    try {
        action();
    } catch (const std::exception &) {
        threw = true;
    }
    assert(threw);
}
class Fixture : public ISerialDevice {
    bool opened = false;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<std::string> lines;

  public:
    bool open() override {
        opened = true;
        return true;
    }
    void close() override {
        opened = false;
    }
    bool isOpen() const override {
        return opened;
    }
    ssize_t write(const std::string &command) override {
        std::lock_guard<std::mutex> l(mutex);
        if (command == "AT+SILENT\r")
            return command.size();
        if (command.rfind("AT+CMGS=", 0) == 0)
            lines.push_back(">");
        else {
            lines.push_back(command.substr(0, command.size() - 1));
            lines.push_back("OK");
        }
        cv.notify_one();
        return command.size();
    }
    std::string readLine(int timeout) override {
        std::unique_lock<std::mutex> l(mutex);
        cv.wait_for(l, std::chrono::milliseconds(timeout), [&] { return !lines.empty(); });
        if (lines.empty())
            return "";
        auto line = lines.front();
        lines.pop_front();
        return line;
    }
};
int main(int argc, char **argv) {
    assert(argc == 2);
    std::string dir = argv[1];
    auto obj = Json::obj();
    obj["quote"] = "Hello \"there\"\n\\\t";
    obj["unicode"] = u8"é λ €";
    obj["list"] = Json::list();
    obj["list"].array.push_back(true);
    assert(Json::parse(obj.dump()).dump() == obj.dump());
    assert(phone::wifiText("Caf\\xc3\\xa9 Guest") == u8"Café Guest");
    assert(phone::wifiText("slash\\\\quote\\\"") == "slash\\quote\"");
    auto scan = WifiManager::parseScanResults(
        "header\n00\t2412\t-70\t[WPA2]\tCaf\\xc3\\xa9 Guest\n01\t2412\t-40\t[WPA2]\tCaf\\xc3\\xa9 "
        "Guest\n02\t2412\tbad\t[WPA2]\tinvalid\n",
        u8"Café Guest");
    assert(scan.size() == 1 && scan[0].ssid == u8"Café Guest" && scan[0].signalDbm == -40 &&
           scan[0].connected);
    std::string dense;
    for (int i = 0; i < 200; ++i)
        dense += "00\t2412\t-50\t[WPA2]\tNetwork " + std::to_string(i) + "\n";
    assert(WifiManager::parseScanResults(dense).size() == 64);
    assert(Json::parse("\"\\uD83D\\uDE00\"").str() == u8"😀");
    for (const auto &input : {"{\"x\":1,\"x\":2}", "01", "[1,]", "1.1", "true false", "\"\\uD800\"",
                              "{", "9223372036854775808"})
        fails([&] { Json::parse(input); });
    fails([] { Json::parse(std::string(20, '[') + std::string(20, ']')); });
    fails([] { Json::parse(std::string("\"\xc0\xaf\"")); });
    phone::Store store(dir);
    assert(store.write("counter", Json(int64_t(0))));
    for (int child = 0; child < 4; ++child) {
        pid_t pid = fork();
        assert(pid >= 0);
        if (pid == 0) {
            phone::Store concurrent(dir);
            for (int i = 0; i < 40; ++i)
                if (!concurrent.update(
                        "counter", [](Json &value) { value = Json(value.integer() + 1); },
                        Json(int64_t(0))))
                    _exit(1);
            _exit(0);
        }
    }
    for (int child = 0; child < 4; ++child) {
        int status;
        assert(wait(&status) > 0);
        assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    assert(store.read("counter", Json(int64_t(0))).integer() == 160);
    std::ofstream(dir + "/counter.json.tmp") << "interrupted partial write";
    assert(store.read("counter", Json(int64_t(0))).integer() == 160);
    {
        std::ofstream bad(dir + "/bad.json");
        bad << "{broken";
    }
    assert(!store.update("bad", [](Json &list) { list.array.push_back("lost"); }));
    assert(!store.health().empty());
    std::ifstream bad(dir + "/bad.json");
    std::string bytes;
    std::getline(bad, bytes);
    assert(bytes == "{broken");
    assert(store.write("wrong", Json::obj()));
    assert(!store.update("wrong", [](Json &list) { list.array.push_back(1); }));
    std::ofstream(dir + "/RESTORE_IN_PROGRESS") << "incomplete";
    assert(!store.write("counter", Json(int64_t(999))));
    std::filesystem::remove(dir + "/RESTORE_IN_PROGRESS");
    assert(store.read("counter", Json(int64_t(0))).integer() == 160);
    Graphics graphics;
    assert(graphics.getTextWidth(u8"é € Δ", FontSize::MEDIUM) == 35);
    assert(graphics.getTextWidth(u8"你好", FontSize::SMALL) == 12);
    graphics.setClip(10, 10, 5, 5);
    graphics.fillRect(0, 0, 240, 320, 0x123456);
    assert(graphics.getBuffer()[10 * 240 + 10] == 0x123456);
    assert(graphics.getBuffer()[9 * 240 + 10] != 0x123456);
    graphics.resetClip();
    assert(graphics.drawTextWrapped(0, 0, 30, 15, "abc def ghi", 0xffffff, FontSize::MEDIUM, 100) ==
           2);
    assert(graphics.drawTextWrapped(0, 0, 30, 30, u8"é €", 0xffffff, FontSize::MEDIUM, 100) == 0);
    auto hello = phone::sms::decode("000005912143F500006210112100000005E8329BFD06");
    assert(hello.sender == "+12345" && hello.text == "hello");
    assert(phone::sms::alphabet().size() == 128);
    auto shortSms = phone::sms::encode("+12345", "hello", 1);
    assert(shortSms.size() == 1);
    assert(shortSms[0].pdu.substr(shortSms[0].pdu.size() - 10) == "E8329BFD06");
    auto longSms = phone::sms::encode("+12345", std::string(310, 'a'), 0x1234);
    assert(longSms.size() == 3);
    for (const auto &part : longSms) {
        auto data = phone::sms::unhex(part.pdu);
        assert(data.size() <= 157);
        assert(part.length == int(data.size()) - 1);
        assert(data[1] & 0x40);
    }
    assert(phone::sms::encode("12345", u8"你好", 1).size() == 1);
    fails([] { phone::sms::encode("12345", u8"😀", 1); });
    fails([] { phone::sms::decode("00"); });
    fails([] { phone::sms::encode("123\"45", "x", 1); });
    StkEngine stk;
    StkPrompt prompt;
    assert(stk.parseProactiveCommand("+STKPCI: 0,GET INPUT,04,04456E7465722050494E,4,6", prompt));
    assert(prompt.isPin && prompt.numeric && prompt.minLength == 4 && prompt.maxLength == 6 &&
           prompt.text == "Enter PIN");
    assert(!stk.parseProactiveCommand("+STKPCI: 0,GET INPUT,04,04ZZ,4,6", prompt));
    assert(stk.buildTerminalResponse(0, true, "1234") == "AT+STKTRS=\"00\",\"080031003200330034\"");
    auto device = std::make_shared<Fixture>();
    AtChannel channel(device);
    assert(channel.start());
    std::vector<std::future<AtResponse>> tasks;
    for (int i = 0; i < 16; ++i)
        tasks.push_back(std::async(std::launch::async, [&, i] {
            return channel.sendCommand("AT+TEST=" + std::to_string(i), 1000);
        }));
    for (int i = 0; i < 16; ++i) {
        auto response = tasks[size_t(i)].get();
        assert(response.success && response.lines.size() == 1 &&
               response.lines.front() == "AT+TEST=" + std::to_string(i));
    }
    assert(channel.sendPdu(shortSms[0].pdu, shortSms[0].length).success);
    assert(!channel.sendCommand("AT+SILENT", 20).success);
    assert(!channel.healthy());
    assert(channel.sendCommand("AT", 50).finalStatus == "CHANNEL_UNSYNCHRONIZED");
    channel.stop();
    CalculatorApp calculator;
    calculator.onLaunch();
    calculator.onKeyEvent(PhoneKey::NUM_1, true);
    calculator.onKeyEvent(PhoneKey::NAV_LEFT, true);
    calculator.onKeyEvent(PhoneKey::NUM_0, true);
    calculator.onKeyEvent(PhoneKey::NAV_CENTER, true);
    assert(calculator.value() == "Divide by zero");
    calculator.onKeyEvent(PhoneKey::NUM_2, true);
    assert(calculator.value() == "2");
    T9Engine input;
    input.handleKey(PhoneKey::NUM_2);
    input.handleKey(PhoneKey::NUM_2);
    assert(input.getDisplayText(false) == "B");
    input.commitPending();
    assert(input.getText() == "B");
    input.backspace();
    assert(input.isEmpty());
    auto &interrupts = InterruptManager::getInstance();
    interrupts.showUssdDialog("Test", false);
    interrupts.showIncomingCall("123");
    assert(std::string(interrupts.getLeftSoftkeyLabel()) == "Answer");
    interrupts.dismissType(InterruptType::INCOMING_CALL);
    assert(std::string(interrupts.getLeftSoftkeyLabel()) == "OK");
    assert(interrupts.dispatchKeyEvent(PhoneKey::NAV_CENTER, true));
    assert(!interrupts.hasActiveInterrupt());
    assert(!phone::run({"/this/executable/does/not/exist"}, 50).ok);
    assert(!phone::run({"/bin/sleep", "2"}, 20).ok);
    std::cout << "Core tests passed\n";
}
