#include "clock_app.h"
#include "data_store.h"
#include "graphics.h"
#include "theme.h"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

static uint64_t getNowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

ClockApp::ClockApp() = default;

void ClockApp::onLaunch() {
    is24HourFormat =
        phone::data().read("settings", phone::Json::obj()).at("timefmt").integer() == 0;
    activeTab = ClockTab::DIGITAL_CLOCK;
    stopwatchRunning = false;
    stopwatchElapsedMs = 0;
}

void ClockApp::onClose() {
    stopwatchRunning = false;
}

const char *ClockApp::getLeftSoftkeyLabel() const {
    if (activeTab == ClockTab::DIGITAL_CLOCK) {
        return is24HourFormat ? "12 Hr" : "24 Hr";
    } else {
        return stopwatchRunning ? "Stop" : "Start";
    }
}

const char *ClockApp::getRightSoftkeyLabel() const {
    if (activeTab == ClockTab::STOPWATCH && (stopwatchElapsedMs > 0 || stopwatchRunning)) {
        return "Reset";
    }
    return "Back";
}

bool ClockApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed)
        return false;

    // Carousel tab switching with Left/Right arrows
    if (key == PhoneKey::NAV_RIGHT || key == PhoneKey::NAV_LEFT) {
        activeTab =
            (activeTab == ClockTab::DIGITAL_CLOCK) ? ClockTab::STOPWATCH : ClockTab::DIGITAL_CLOCK;
        return true;
    }

    if (activeTab == ClockTab::DIGITAL_CLOCK) {
        if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
            is24HourFormat = !is24HourFormat;
            phone::data().update(
                "settings", [&](phone::Json &j) { j["timefmt"] = is24HourFormat ? 0 : 1; },
                phone::Json::obj());
            return true;
        }
    } else if (activeTab == ClockTab::STOPWATCH) {
        if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
            // Toggle Start / Stop
            if (!stopwatchRunning) {
                stopwatchRunning = true;
                stopwatchLastTickMs = getNowMs();
            } else {
                stopwatchRunning = false;
            }
            return true;
        } else if (key == PhoneKey::SOFTKEY_RIGHT) {
            if (stopwatchElapsedMs > 0 || stopwatchRunning) {
                // Reset stopwatch
                stopwatchRunning = false;
                stopwatchElapsedMs = 0;
                return true;
            }
            return false; // Exit app via AppManager backstack removal
        }
    }

    return false;
}

void ClockApp::render(Graphics &gfx) {
    // Update stopwatch tick
    if (stopwatchRunning) {
        uint64_t now = getNowMs();
        stopwatchElapsedMs += (now - stopwatchLastTickMs);
        stopwatchLastTickMs = now;
    }

    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    renderTabs(gfx, appTop);

    int contentY = appTop + 26;
    int contentH = appHeight - 26;

    if (activeTab == ClockTab::DIGITAL_CLOCK) {
        renderClock(gfx, contentY, contentH);
    } else {
        renderStopwatch(gfx, contentY, contentH);
    }
}

void ClockApp::renderTabs(Graphics &gfx, int topY) {
    const char *tabs[2] = {"Digital Clock", "Stopwatch"};
    int tabW = Theme::SCREEN_WIDTH / 2;

    for (int i = 0; i < 2; i++) {
        int tx = i * tabW;
        bool isActive = (static_cast<int>(activeTab) == i);

        uint32_t textColor = isActive ? Theme::COLOR_TEXT_PRIMARY : Theme::COLOR_TEXT_MUTED;
        gfx.drawTextCentered(tx, topY + 6, tabW, tabs[i], textColor, FontSize::SMALL);

        if (isActive) {
            gfx.fillRect(tx + 12, topY + 22, tabW - 24, 2, Theme::COLOR_TEXT_PRIMARY);
        }
    }

    gfx.drawLine(0, topY + 24, Theme::SCREEN_WIDTH, topY + 24, 0x1A1A1A);
}

void ClockApp::renderClock(Graphics &gfx, int topY, int /*height*/) {
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&now_c);

    // Format time: HH:MM:SS
    int hour = tm.tm_hour;
    std::string ampm = "";
    if (!is24HourFormat) {
        ampm = (hour >= 12) ? " PM" : " AM";
        hour = hour % 12;
        if (hour == 0)
            hour = 12;
    }

    std::ostringstream timeOss;
    timeOss << std::setfill('0') << std::setw(2) << hour << ":" << std::setfill('0') << std::setw(2)
            << tm.tm_min << ":" << std::setfill('0') << std::setw(2) << tm.tm_sec << ampm;

    // Big Time Display Box
    int boxY = topY + 24;
    gfx.fillRoundedRect(12, boxY, Theme::SCREEN_WIDTH - 24, 60, 6, 0x141414);
    gfx.drawRoundedRect(12, boxY, Theme::SCREEN_WIDTH - 24, 60, 6, 0x2A2A2A, 1);

    gfx.drawTextCentered(12, boxY + 18, Theme::SCREEN_WIDTH - 24, timeOss.str(),
                         Theme::COLOR_TEXT_PRIMARY, FontSize::LARGE);

    // Date
    char dateBuf[64];
    std::strftime(dateBuf, sizeof(dateBuf), "%A, %b %d, %Y", &tm);
    gfx.drawTextCentered(0, topY + 105, Theme::SCREEN_WIDTH, dateBuf, 0x50DC78, FontSize::MEDIUM);

    // Timezone
    char tzBuf[32];
    std::strftime(tzBuf, sizeof(tzBuf), "Local Timezone: %Z", &tm);
    gfx.drawTextCentered(0, topY + 130, Theme::SCREEN_WIDTH, tzBuf, Theme::COLOR_TEXT_MUTED,
                         FontSize::SMALL);

    // Instruction hints
    int hintY = topY + 175;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH, "Left softkey: 12h / 24h",
                         Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 18, Theme::SCREEN_WIDTH, "Left / Right: Switch tab",
                         Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
}

void ClockApp::renderStopwatch(Graphics &gfx, int topY, int /*height*/) {
    uint64_t totalMs = stopwatchElapsedMs;
    uint32_t mins = (totalMs / 60000) % 60;
    uint32_t secs = (totalMs / 1000) % 60;
    uint32_t ms = (totalMs % 1000) / 10;

    std::ostringstream swOss;
    swOss << std::setfill('0') << std::setw(2) << mins << ":" << std::setfill('0') << std::setw(2)
          << secs << "." << std::setfill('0') << std::setw(2) << ms;

    int boxY = topY + 24;
    gfx.fillRoundedRect(12, boxY, Theme::SCREEN_WIDTH - 24, 60, 6, 0x141414);
    gfx.drawRoundedRect(12, boxY, Theme::SCREEN_WIDTH - 24, 60, 6,
                        stopwatchRunning ? 0x50DC78 : 0x2A2A2A, 1);

    gfx.drawTextCentered(12, boxY + 18, Theme::SCREEN_WIDTH - 24, swOss.str(),
                         Theme::COLOR_TEXT_PRIMARY, FontSize::LARGE);

    int statusY = topY + 105;
    std::string statusStr =
        stopwatchRunning ? "RUNNING" : (stopwatchElapsedMs > 0 ? "PAUSED" : "STOPPED");
    uint32_t statusColor = stopwatchRunning ? 0x50DC78 : Theme::COLOR_TEXT_MUTED;
    gfx.drawTextCentered(0, statusY, Theme::SCREEN_WIDTH, statusStr, statusColor, FontSize::MEDIUM);

    int hintY = topY + 160;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH, "Press OK to Start / Stop",
                         Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
    gfx.drawTextCentered(0, hintY + 20, Theme::SCREEN_WIDTH, "Press Right Softkey to Reset",
                         Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
}
