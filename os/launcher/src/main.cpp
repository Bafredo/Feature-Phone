#ifndef TARGET_EMBEDDED
#include "x11_display.h"
#endif
#include "fb_display.h"
#include <memory>
#include "graphics.h"
#include "theme.h"
#include "status_bar.h"
#include "softkey_bar.h"
#include "grid_launcher.h"
#include "app_manager.h"
#include "interrupt_manager.h"
#include "telephony_client.h"

// Core Apps
#include "../apps/calls/calls_app.h"
#include "../apps/sms/sms_app.h"
#include "../apps/contacts/contacts_app.h"
#include "../apps/calculator/calculator_app.h"
#include "../apps/clock/clock_app.h"
#include "../apps/alarms/alarms_app.h"
#include "../apps/settings/settings_app.h"
#include "../apps/wifi/wifi_app.h"

#include <iostream>
#include <chrono>
#include <thread>
#include <ctime>
#include <iomanip>
#include <sstream>

std::string getCurrentTimeStr() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    std::tm now_tm = *std::localtime(&now_c);

    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << now_tm.tm_hour << ":"
        << std::setfill('0') << std::setw(2) << now_tm.tm_min;
    return oss.str();
}

int main(int argc, char* argv[]) {
    int scale = 2; // Default 2x upscale (480x640) for crisp monitor view
    bool isTestMode = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--test") {
            isTestMode = true;
        } else if (std::isdigit(arg[0])) {
            scale = std::max(1, std::atoi(argv[i]));
        }
    }

    std::cout << "========================================================" << std::endl;
    std::cout << "  FeaturePhone OS Desktop Simulator (Pure Black Edition)" << std::endl;
    std::cout << "========================================================" << std::endl;
    std::cout << "Controls:" << std::endl;
    std::cout << "  • Arrow Keys        : 5-way D-Pad (Up, Down, Left, Right)" << std::endl;
    std::cout << "  • Enter / Space     : Center / OK (Select focused app)" << std::endl;
    std::cout << "  • F1 / 'Q'          : Left Softkey (Contextual action)" << std::endl;
    std::cout << "  • F2 / Esc / Backsp : Right Softkey (Back / Delete)" << std::endl;
    std::cout << "  • Numpad (0-9, *, #): 3x4 Numeric Keypad (T9 typing)" << std::endl;
    std::cout << "  • 'C' / 'E'         : Green Call / Red End buttons" << std::endl;
    std::cout << "========================================================" << std::endl;

    std::unique_ptr<DisplayDriver> display;
#ifndef TARGET_EMBEDDED
    if (std::getenv("DISPLAY") != nullptr) {
        display = std::make_unique<X11DisplayDriver>();
    } else {
        display = std::make_unique<FramebufferDisplayDriver>();
    }
#else
    display = std::make_unique<FramebufferDisplayDriver>();
#endif

    if (!display->init(scale)) {
        std::cerr << "Failed to initialize display driver." << std::endl;
        return 1;
    }

    Graphics gfx;
    StatusBar statusBar;
    SoftkeyBar softkeyBar;
    GridLauncher gridLauncher;

    // Register Core Apps in AppManager
    auto callsApp = std::make_shared<CallsApp>();
    auto smsApp = std::make_shared<SmsApp>();
    auto contactsApp = std::make_shared<ContactsApp>();
    auto calcApp = std::make_shared<CalculatorApp>();
    auto clockApp = std::make_shared<ClockApp>();
    auto alarmsApp = std::make_shared<AlarmsApp>();
    auto settingsApp = std::make_shared<SettingsApp>();
    auto wifiApp = std::make_shared<WifiApp>();

    AppManager::getInstance().registerApp(callsApp);
    AppManager::getInstance().registerApp(smsApp);
    AppManager::getInstance().registerApp(contactsApp);
    AppManager::getInstance().registerApp(calcApp);
    AppManager::getInstance().registerApp(clockApp);
    AppManager::getInstance().registerApp(alarmsApp);
    AppManager::getInstance().registerApp(settingsApp);
    AppManager::getInstance().registerApp(wifiApp);

    // Initialize Telephony Event Handlers & IPC Client
    TelephonyEventHandlers thHandlers;
    thHandlers.onIncomingCall = [&](const std::string& number, const std::string& name) {
        InterruptManager::getInstance().showIncomingCall(number, name);
    };
    thHandlers.onCallConnected = [&](const std::string& /*number*/) {
        InterruptManager::getInstance().dismissCurrentInterrupt();
        AppManager::getInstance().launchApp("calls");
    };
    thHandlers.onCallEnded = [&](const std::string& /*reason*/) {
        InterruptManager::getInstance().dismissCurrentInterrupt();
    };
    thHandlers.onSmsReceived = [&](const std::string& /*sender*/, const std::string& /*text*/, bool /*flash*/) {
        gridLauncher.setBadge("sms", 1);
    };
    thHandlers.onUssdResponse = [&](const std::string& msg, bool sessionActive) {
        InterruptManager::getInstance().showUssdDialog(msg, sessionActive);
    };
    thHandlers.onStkPrompt = [&](const std::string& /*cmd*/, const std::string& title, const std::string& text, bool isPin) {
        InterruptManager::getInstance().showStkPrompt(title, text, isPin);
    };
    thHandlers.onSignalUpdate = [&](int bars, int /*csq*/, const std::string& carrier) {
        statusBar.updateCellularSignal(bars);
        statusBar.setCarrierName(carrier);
    };
    TelephonyClient::getInstance().setHandlers(thHandlers);
    TelephonyClient::getInstance().connect("/tmp/telephonyd.sock");

    if (isTestMode) {
        std::cout << "[Test Mode] Running automated simulation for Clock, Alarms, Settings & Telephony Interrupts..." << std::endl;
        std::string testTime = "12:00";
        statusBar.updateClock(testTime);

        // 1. Render Home
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        gridLauncher.render(gfx, testTime);
        softkeyBar.setLabels("Select", "Back");
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());

        // 2. Launch Clock App (Digital Clock)
        AppManager::getInstance().launchApp("clock");
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        clockApp->render(gfx);
        softkeyBar.setLabels(clockApp->getLeftSoftkeyLabel(), clockApp->getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/clock_digital.ppm");

        // 3. Switch Carousel Tab to Stopwatch
        clockApp->onKeyEvent(PhoneKey::NAV_RIGHT, true);
        clockApp->onKeyEvent(PhoneKey::NAV_CENTER, true); // Start stopwatch
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        clockApp->render(gfx);
        softkeyBar.setLabels(clockApp->getLeftSoftkeyLabel(), clockApp->getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/clock_stopwatch.ppm");

        // Close Clock
        AppManager::getInstance().closeCurrentApp();

        // 4. Launch Alarms App
        AppManager::getInstance().launchApp("alarms");
        alarmsApp->onKeyEvent(PhoneKey::NAV_CENTER, true); // Toggle first alarm
        alarmsApp->onKeyEvent(PhoneKey::NAV_DOWN, true);   // Move to 2nd alarm
        alarmsApp->onKeyEvent(PhoneKey::NAV_RIGHT, true);  // Adjust minutes (+15m)
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        alarmsApp->render(gfx);
        softkeyBar.setLabels(alarmsApp->getLeftSoftkeyLabel(), alarmsApp->getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/alarms_view.ppm");

        // Close Alarms
        AppManager::getInstance().closeCurrentApp();

        // 5. Launch Settings App
        AppManager::getInstance().launchApp("settings");
        settingsApp->onKeyEvent(PhoneKey::NAV_RIGHT, true); // Increase brightness
        settingsApp->onKeyEvent(PhoneKey::NAV_DOWN, true);  // Move to Screen Timeout
        settingsApp->onKeyEvent(PhoneKey::NAV_RIGHT, true); // Cycle timeout
        settingsApp->onKeyEvent(PhoneKey::NAV_DOWN, true);  // Move to Ringtone
        settingsApp->onKeyEvent(PhoneKey::NAV_DOWN, true);  // Move to Keytones
        settingsApp->onKeyEvent(PhoneKey::NAV_CENTER, true);// Toggle Keytones
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        settingsApp->render(gfx);
        softkeyBar.setLabels(settingsApp->getLeftSoftkeyLabel(), settingsApp->getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/settings_view.ppm");

        // Close Settings
        AppManager::getInstance().closeCurrentApp();

        // 6. Test Incoming Call Telephony Interrupt
        InterruptManager::getInstance().showIncomingCall("+254 712 345 678", "Alice");
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        InterruptManager::getInstance().render(gfx);
        softkeyBar.setLabels(InterruptManager::getInstance().getLeftSoftkeyLabel(), InterruptManager::getInstance().getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/sim_incoming_call.ppm");
        InterruptManager::getInstance().dismissCurrentInterrupt();

        // 7. Test USSD Dialog Interrupt
        InterruptManager::getInstance().showUssdDialog("Airtime balance: KES 250.00. 1: Buy Bundles, 2: M-Pesa Menu", true);
        InterruptManager::getInstance().dispatchKeyEvent(PhoneKey::NUM_2, true);
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        InterruptManager::getInstance().render(gfx);
        softkeyBar.setLabels(InterruptManager::getInstance().getLeftSoftkeyLabel(), InterruptManager::getInstance().getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/sim_ussd_dialog.ppm");
        InterruptManager::getInstance().dismissCurrentInterrupt();

        // 8. Test STK Proactive Command Interrupt (M-Pesa PIN Entry)
        InterruptManager::getInstance().showStkPrompt("M-Pesa PIN", "Enter M-Pesa PIN:", true);
        InterruptManager::getInstance().dispatchKeyEvent(PhoneKey::NUM_1, true);
        InterruptManager::getInstance().dispatchKeyEvent(PhoneKey::NUM_2, true);
        InterruptManager::getInstance().dispatchKeyEvent(PhoneKey::NUM_3, true);
        InterruptManager::getInstance().dispatchKeyEvent(PhoneKey::NUM_4, true);
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        InterruptManager::getInstance().render(gfx);
        softkeyBar.setLabels(InterruptManager::getInstance().getLeftSoftkeyLabel(), InterruptManager::getInstance().getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/sim_stk_mpesa.ppm");
        InterruptManager::getInstance().dismissCurrentInterrupt();

        // 9. Launch Wi-Fi App (Station / Client Mode)
        AppManager::getInstance().launchApp("wifi");
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        wifiApp->render(gfx);
        softkeyBar.setLabels(wifiApp->getLeftSoftkeyLabel(), wifiApp->getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/wifi_station.ppm");

        // Switch to Hotspot (AP) tab and activate hotspot
        wifiApp->onKeyEvent(PhoneKey::NAV_RIGHT, true);
        wifiApp->onKeyEvent(PhoneKey::NAV_CENTER, true); // Toggle Hotspot active
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);
        wifiApp->render(gfx);
        softkeyBar.setLabels(wifiApp->getLeftSoftkeyLabel(), wifiApp->getRightSoftkeyLabel());
        softkeyBar.render(gfx);
        display->flush(gfx.getBuffer());
        gfx.savePPM("/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/wifi_hotspot.ppm");
        AppManager::getInstance().closeCurrentApp();

        std::cout << "[Test Mode] All apps, interrupts, and Wi-Fi features tested and rendered successfully." << std::endl;
        display->close();
        return 0;
    }

    // Connect Keyboard Callback
    display->setKeyCallback([&](PhoneKey key, bool isPressed) {
        if (!isPressed) return; // Process on key press

        // Priority 0: Active Interrupt takes highest precedence
        if (InterruptManager::getInstance().hasActiveInterrupt()) {
            InterruptManager::getInstance().dispatchKeyEvent(key, isPressed);
            return;
        }

        // If an app is active in foreground, forward input to it
        if (!AppManager::getInstance().isHomeActive()) {
            AppManager::getInstance().dispatchKeyEvent(key, isPressed);
            return;
        }

        // --- Home Screen Key Handling ---
        switch (key) {
            case PhoneKey::NAV_UP:
                gridLauncher.moveFocus(-1, 0);
                break;
            case PhoneKey::NAV_DOWN:
                gridLauncher.moveFocus(1, 0);
                break;
            case PhoneKey::NAV_LEFT:
                gridLauncher.moveFocus(0, -1);
                break;
            case PhoneKey::NAV_RIGHT:
                gridLauncher.moveFocus(0, 1);
                break;
            case PhoneKey::NAV_CENTER:
            case PhoneKey::SOFTKEY_LEFT: {
                const auto& item = gridLauncher.getFocusedItem();
                if (!AppManager::getInstance().launchApp(item.id)) {
                    std::cout << "[Launcher] App not yet implemented: " << item.title << std::endl;
                }
                break;
            }
            case PhoneKey::KEY_CALL:
                AppManager::getInstance().launchApp("calls");
                break;
            case PhoneKey::KEY_END:
                // Already on home screen
                break;
            case PhoneKey::NUM_0: case PhoneKey::NUM_1: case PhoneKey::NUM_2:
            case PhoneKey::NUM_3: case PhoneKey::NUM_4: case PhoneKey::NUM_5:
            case PhoneKey::NUM_6: case PhoneKey::NUM_7: case PhoneKey::NUM_8:
            case PhoneKey::NUM_9: {
                // Pressing a digit on home screen opens dialer with that digit!
                AppManager::getInstance().launchApp("calls");
                callsApp->onKeyEvent(key, true);
                break;
            }
            default:
                break;
        }
    });

    // Main 60 FPS loop
    bool running = true;
    auto lastClockUpdate = std::chrono::steady_clock::now();
    std::string currentTime = getCurrentTimeStr();
    statusBar.updateClock(currentTime);

    while (running) {
        auto frameStart = std::chrono::steady_clock::now();

        // 1. Poll window & keyboard events
        if (!display->pollEvents()) {
            running = false;
            break;
        }

        // 2. Update Clock once every second
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::seconds>(now - lastClockUpdate).count() >= 1) {
            currentTime = getCurrentTimeStr();
            statusBar.updateClock(currentTime);
            lastClockUpdate = now;
        }

        // 3. Render Pure Black UI Frame
        gfx.clear(Theme::COLOR_BG_CANVAS);
        statusBar.render(gfx);

        if (InterruptManager::getInstance().hasActiveInterrupt()) {
            InterruptManager::getInstance().render(gfx);
            softkeyBar.setLabels(InterruptManager::getInstance().getLeftSoftkeyLabel(),
                                 InterruptManager::getInstance().getRightSoftkeyLabel());
        } else if (AppManager::getInstance().isHomeActive()) {
            gridLauncher.render(gfx, currentTime);
            softkeyBar.setLabels("Select", "Back");
        } else {
            App* fgApp = AppManager::getInstance().getForegroundApp();
            fgApp->render(gfx);
            softkeyBar.setLabels(fgApp->getLeftSoftkeyLabel(), fgApp->getRightSoftkeyLabel());
        }

        softkeyBar.render(gfx);

        // 4. Flush to X11 Display
        display->flush(gfx.getBuffer());

        // 5. 60 FPS frame timing cap (~16.6ms)
        auto frameDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - frameStart
        ).count();
        if (frameDuration < 16) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16 - frameDuration));
        }
    }

    display->close();
    std::cout << "Simulator exited cleanly." << std::endl;
    return 0;
}
