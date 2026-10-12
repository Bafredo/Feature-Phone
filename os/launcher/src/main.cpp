#ifndef TARGET_EMBEDDED
#include "x11_display.h"
#endif
#include "../../common/rpc_client.h"
#include "../apps/alarms/alarms_app.h"
#include "../apps/calculator/calculator_app.h"
#include "../apps/calls/calls_app.h"
#include "../apps/clock/clock_app.h"
#include "../apps/contacts/contacts_app.h"
#include "../apps/settings/settings_app.h"
#include "../apps/sms/sms_app.h"
#include "../apps/stk/stk_app.h"
#include "../apps/wifi/wifi_app.h"
#include "app_manager.h"
#include "fb_display.h"
#include "graphics.h"
#include "grid_launcher.h"
#include "headless_display.h"
#include "interrupt_manager.h"
#include "power_manager.h"
#include "softkey_bar.h"
#include "status_bar.h"
#include "telephony_client.h"
#include <csignal>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
static volatile sig_atomic_t quit = 0;
static void signalHandler(int) {
    quit = 1;
}
static std::string clockText(bool hours24) {
    time_t now = time(nullptr);
    std::tm tm{};
    localtime_r(&now, &tm);
    char text[16];
    strftime(text, sizeof(text), hours24 ? "%H:%M" : "%I:%M %p", &tm);
    return text;
}
int main(int argc, char **argv) {
    bool headless = false, test = false;
    int scale = 2, frames = 0;
    std::string output = "/tmp/featurephone-screens", app, keys;
    try {
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--headless")
                headless = true;
            else if (arg == "--test") {
                headless = true;
                test = true;
            } else if (arg == "--output" && i + 1 < argc)
                output = argv[++i];
            else if (arg == "--frames" && i + 1 < argc)
                frames = std::stoi(argv[++i]);
            else if (arg == "--app" && i + 1 < argc)
                app = argv[++i];
            else if (arg == "--keys" && i + 1 < argc)
                keys = argv[++i];
            else if (arg == "--help") {
                std::cout << "launcher [scale] [--headless] [--test] [--output DIR] [--frames N] "
                             "[--app ID] [--keys 0123...]\n";
                return 0;
            } else if (!arg.empty() && arg.find_first_not_of("0123456789") == std::string::npos)
                scale = std::stoi(arg);
            else
                throw std::runtime_error("Unknown option: " + arg);
        }
        if (scale < 1 || scale > 8 || frames < 0)
            throw std::runtime_error("Invalid scale or frame count");
        signal(SIGINT, signalHandler);
        signal(SIGTERM, signalHandler);
        std::unique_ptr<DisplayDriver> display;
        if (headless)
            display = std::make_unique<HeadlessDisplayDriver>();
#ifndef TARGET_EMBEDDED
        else if (std::getenv("DISPLAY"))
            display = std::make_unique<X11DisplayDriver>();
#endif
        else
            display = std::make_unique<FramebufferDisplayDriver>(
                phone::env("FEATUREPHONE_FB_DEVICE", "/dev/fb0"));
        if (!display->init(scale))
            return 1;
        Graphics gfx;
        StatusBar bar;
        SoftkeyBar softkeys;
        GridLauncher grid;
        PowerManager power;
        auto calls = std::make_shared<CallsApp>();
        auto sms = std::make_shared<SmsApp>();
        auto contacts = std::make_shared<ContactsApp>();
        auto calculator = std::make_shared<CalculatorApp>();
        auto clock = std::make_shared<ClockApp>();
        auto alarms = std::make_shared<AlarmsApp>();
        auto settings = std::make_shared<SettingsApp>();
        auto wifi = std::make_shared<WifiApp>();
        auto stk = std::make_shared<StkApp>();
        bool stkVisible = false;
        auto &manager = AppManager::getInstance();
        for (const auto &item : std::vector<std::shared_ptr<App>>{
                 calls, sms, contacts, calculator, clock, alarms, settings, wifi, stk})
            manager.registerApp(item);
        auto &interrupts = InterruptManager::getInstance();
        auto &telephony = TelephonyClient::getInstance();
        std::string banner = phone::data().error;
        int64_t bannerUntil = phone::nowMs() + 5000;
        std::string callState = "idle";
        TelephonyEventHandlers handlers;
        handlers.onIncomingCall = [&](const std::string &n, const std::string &name) {
            interrupts.showIncomingCall(n, name);
            power.wake();
        };
        handlers.onSmsReceived = [&](const std::string &n, const std::string &body, bool flash) {
            sms->reload();
            if (flash)
                interrupts.showNotice("Flash message", body);
            else {
                banner = "Message from " + n;
                bannerUntil = phone::nowMs() + 4000;
            }
        };
        handlers.onUssdResponse = [&](const std::string &message, bool active) {
            interrupts.showUssdDialog(message, active);
            power.wake();
        };

        handlers.onSignalUpdate = [&](int bars, int, const std::string &carrier) {
            bar.updateCellularSignal(bars);
            bar.setCarrierName(carrier.empty() ? "No service" : carrier);
        };
        handlers.onEvent = [&](const phone::Json &event) {
            calls->onServiceEvent(event);
            sms->onServiceEvent(event);
            stk->onServiceEvent(event);
            auto name = event.at("event").str();
            if (name == "call_connected" ||
                (name == "state" && event.at("call_state").str() == "active")) {
                callState = "active";
                if (manager.isHomeActive() || manager.getForegroundApp() != calls.get())
                    interrupts.showActiveCall(event.at("number").str(),
                                              event.at("connected_at").integer());
                else
                    interrupts.dismissType(InterruptType::INCOMING_CALL);
            }
            if (name == "stk_prompt") {
                interrupts.showStkPrompt(event);
                power.wake();
            }
            if (name == "ussd_end")
                interrupts.dismissType(InterruptType::USSD_DIALOG);
            if (name == "stk_end")
                interrupts.dismissType(InterruptType::STK_PROMPT);
            if (name == "result" && event.at("action").str() == "unlock_sim")
                interrupts.simPinResult(event);
            if (name == "state") {
                if (event.at("sim").str() == "SIM PIN")
                    interrupts.showSimPin();
                else
                    interrupts.dismissType(InterruptType::SIM_PIN);
                bool supported = event.at("stk_supported").flag();
                if (supported && !stkVisible) {
                    grid.addItem({"stk", "SIM Apps", IconType::STK, 0});
                    stkVisible = true;
                } else if (!supported && stkVisible) {
                    grid.removeItem("stk");
                    stkVisible = false;
                }
                callState = event.at("call_state").str();
                if (callState == "incoming")
                    interrupts.showIncomingCall(event.at("number").str());
            }
            if (name == "call_ended" || (name == "state" && callState == "idle")) {
                callState = "idle";
                interrupts.dismissType(InterruptType::INCOMING_CALL);
                interrupts.dismissType(InterruptType::ACTIVE_CALL);
            }
            if (name == "service_disconnected") {
                bar.setCarrierName("Modem offline");
                bar.updateCellularSignal(0);
                banner = "Modem reconnecting";
                bannerUntil = phone::nowMs() + 4000;
            }
            if (name == "service_error" || (name == "result" && !event.at("ok").flag())) {
                banner = event.at("error").str(event.at("message").str());
                bannerUntil = phone::nowMs() + 5000;
            }
        };
        telephony.setHandlers(handlers);
        if (!test)
            telephony.connect();
        phone::RpcClient alarmClient("alarmd");
        int64_t nextAlarm = 0, nextSystem = 0;
        bool alarmPending = false;
        std::vector<uint32_t> previousFrame(240 * 320, 0xffffffff);
        bool frameChanged = true;
        bool hours24 = settings->is24HourFormat();
        auto render = [&] {
            gfx.resetClip();
            gfx.clear();
            bar.render(gfx);
            gfx.setClip(0, Theme::STATUS_BAR_HEIGHT, 240,
                        320 - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT);
            if (interrupts.hasActiveInterrupt()) {
                interrupts.render(gfx);
                softkeys.setLabels(interrupts.getLeftSoftkeyLabel(),
                                   interrupts.getRightSoftkeyLabel());
            } else if (manager.isHomeActive()) {
                grid.render(gfx, clockText(hours24));
                softkeys.setLabels("Select", "Back");
            } else {
                auto current = manager.getForegroundApp();
                current->render(gfx);
                softkeys.setLabels(current->getLeftSoftkeyLabel(), current->getRightSoftkeyLabel());
            }
            if (!banner.empty() && phone::nowMs() < bannerUntil) {
                gfx.fillRect(0, Theme::STATUS_BAR_HEIGHT, 240, 15, 0x303030);
                gfx.drawTextEllipsis(8, Theme::STATUS_BAR_HEIGHT + 3, 224, banner, 0xffffff,
                                     FontSize::SMALL);
            }
            gfx.resetClip();
            softkeys.render(gfx);
            frameChanged = std::memcmp(previousFrame.data(), gfx.getBuffer(),
                                       previousFrame.size() * sizeof(uint32_t)) != 0;
            if (frameChanged) {
                std::copy(gfx.getBuffer(), gfx.getBuffer() + previousFrame.size(),
                          previousFrame.begin());
                display->flush(gfx.getBuffer());
            }
        };
        auto keyEvent = [&](PhoneKey key, bool pressed) {
            if (!pressed)
                return;
            bool wakeOnly = power.wake();
            if (wakeOnly)
                return;
            if (interrupts.hasActiveInterrupt()) {
                interrupts.dispatchKeyEvent(key, true);
                return;
            }
            if (!manager.isHomeActive()) {
                manager.dispatchKeyEvent(key, true);
                return;
            }
            if (key == PhoneKey::NAV_UP)
                grid.moveFocus(-1, 0);
            else if (key == PhoneKey::NAV_DOWN)
                grid.moveFocus(1, 0);
            else if (key == PhoneKey::NAV_LEFT)
                grid.moveFocus(0, -1);
            else if (key == PhoneKey::NAV_RIGHT)
                grid.moveFocus(0, 1);
            else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT)
                manager.launchApp(grid.getFocusedItem().id);
            else if (key == PhoneKey::KEY_CALL)
                manager.launchApp("calls");
            else if (key >= PhoneKey::NUM_0 && key <= PhoneKey::NUM_9) {
                manager.launchApp("calls");
                calls->onKeyEvent(key, true);
            }
        };
        display->setKeyCallback(keyEvent);
        if (!app.empty() && !manager.launchApp(app))
            throw std::runtime_error("Unknown app");
        auto inject = [&](char c) {
            if (c >= '0' && c <= '9')
                keyEvent(PhoneKey(int(PhoneKey::NUM_0) + c - '0'), true);
            else if (c == '#')
                keyEvent(PhoneKey::KEY_HASH, true);
            else if (c == '*')
                keyEvent(PhoneKey::KEY_STAR, true);
            else if (c == 'u')
                keyEvent(PhoneKey::NAV_UP, true);
            else if (c == 'd')
                keyEvent(PhoneKey::NAV_DOWN, true);
            else if (c == 'l')
                keyEvent(PhoneKey::NAV_LEFT, true);
            else if (c == 'r')
                keyEvent(PhoneKey::NAV_RIGHT, true);
            else if (c == 'q')
                keyEvent(PhoneKey::SOFTKEY_LEFT, true);
            else if (c == 'b')
                keyEvent(PhoneKey::SOFTKEY_RIGHT, true);
            else if (c == 'c')
                keyEvent(PhoneKey::KEY_CALL, true);
            else if (c == 'e')
                keyEvent(PhoneKey::KEY_END, true);
            else if (c == ' ')
                keyEvent(PhoneKey::NAV_CENTER, true);
        };
        if (test) {
            std::filesystem::create_directories(output);
            render();
            gfx.savePPM(output + "/home.ppm");
            for (const auto &id : {"calls", "sms", "contacts", "calculator", "clock", "alarms",
                                   "settings", "wifi"}) {
                manager.launchApp(id);
                render();
                gfx.savePPM(output + "/" + id + ".ppm");
                manager.returnToHome();
            }
            interrupts.showIncomingCall("+254712345678", "Incoming caller");
            render();
            gfx.savePPM(output + "/incoming.ppm");
            interrupts.dismissType(InterruptType::INCOMING_CALL);
            interrupts.showUssdDialog(
                "Carrier balance: 250. Select 1 for bundles or 2 for account services.", true);
            render();
            gfx.savePPM(output + "/ussd.ppm");
            interrupts.dismissType(InterruptType::USSD_DIALOG);
            interrupts.showSimPin();
            render();
            gfx.savePPM(output + "/sim-pin.ppm");
            interrupts.dismissType(InterruptType::SIM_PIN);
            auto prompt = phone::Json::obj();
            prompt["session"] = "fixture";
            prompt["cmd"] = "get_input";
            prompt["title"] = "SIM services";
            prompt["text"] = "Enter your service PIN";
            prompt["is_pin"] = true;
            prompt["numeric"] = true;
            prompt["min"] = 4;
            prompt["max"] = 6;
            interrupts.showStkPrompt(prompt);
            render();
            gfx.savePPM(output + "/stk.ppm");
            interrupts.dismissType(InterruptType::STK_PROMPT);
            interrupts.showAlarm("fixture", "Wake up", [](bool) { return false; });
            render();
            gfx.savePPM(output + "/alarm.ppm");
            interrupts.dismissType(InterruptType::ALARM);
            display->close();
            std::cout << "Screens saved to " << output << '\n';
            return 0;
        }
        if (headless && frames == 0)
            frames = 1;
        int frame = 0;
        size_t keyIndex = 0;
        while (!quit && (frames == 0 || frame < frames)) {
            auto start = phone::nowMs();
            if (!display->pollEvents())
                break;
            telephony.pump();
            interrupts.tick();
            wifi->tick();
            for (const auto &e : alarmClient.pump()) {
                alarmPending = false;
                if (e.at("ok").flag()) {
                    if (!e.at("storage_error").str().empty()) {
                        banner = e.at("storage_error").str();
                        bannerUntil = start + 2000;
                    }
                    if (!e.at("audio_error").str().empty()) {
                        banner = e.at("audio_error").str();
                        bannerUntil = start + 2000;
                    }
                    if (e.at("active").array.empty())
                        interrupts.dismissType(InterruptType::ALARM);
                    else {
                        auto a = e.at("active").array.front();
                        auto key = a.at("key").str();
                        interrupts.showAlarm(
                            key, (a.at("missed").flag() ? "Missed: " : "") + a.at("label").str(),
                            [&, key](bool snooze) {
                                auto req = phone::Json::obj();
                                req["action"] = snooze ? "snooze" : "dismiss";
                                req["key"] = key;
                                alarmPending = alarmClient.request(req);
                                return alarmPending;
                            });
                    }
                } else if (e.at("action").str() != "get_state") {
                    banner = e.at("error").str();
                    bannerUntil = phone::nowMs() + 4000;
                }
            }
            if (start >= nextAlarm && !alarmPending) {
                auto req = phone::Json::obj();
                req["action"] = "get_state";
                alarmPending = alarmClient.request(req);
                nextAlarm = start + 1000;
            }
            if (start >= nextSystem) {
                power.tick(interrupts.hasActiveInterrupt() || callState != "idle");
                bar.updateBattery(power.capacity(), power.charging());
                grid.setBadge("sms", sms->unreadCount());
                int missed = 0;
                for (const auto &log : phone::data().read("calls").array)
                    if (log.at("unread").flag())
                        ++missed;
                grid.setBadge("calls", missed);
                hours24 =
                    phone::data().read("settings", phone::Json::obj()).at("timefmt").integer() == 0;
                auto storageError = phone::data().health();
                if (!storageError.empty()) {
                    banner = storageError;
                    bannerUntil = start + 2000;
                }
                bar.updateWifiStatus(wifi->connected(), wifi->isAp());
                nextSystem = start + 1000;
            }
            if (keyIndex < keys.size() && frame % 4 == 0)
                inject(keys[keyIndex++]);
            if (!power.sleeping())
                render();
            ++frame;
            auto elapsed = phone::nowMs() - start;
            int cap = power.sleeping() ? 100 : frameChanged ? 33 : 66;
            if (elapsed < cap)
                std::this_thread::sleep_for(std::chrono::milliseconds(cap - elapsed));
        }
        if (headless) {
            std::filesystem::create_directories(output);
            render();
            gfx.savePPM(output + "/screen.ppm");
        }
        manager.returnToHome();
        telephony.disconnect();
        display->close();
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "Launcher: " << e.what() << '\n';
        return 1;
    }
}
