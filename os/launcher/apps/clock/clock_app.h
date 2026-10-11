#pragma once
#include "app.h"
#include <string>

enum class ClockTab {
    DIGITAL_CLOCK = 0,
    STOPWATCH = 1
};

class ClockApp : public App {
public:
    ClockApp();

    const char* getId() const override { return "clock"; }
    const char* getTitle() const override { return "Clock"; }

    void onLaunch() override;
    void onClose() override;
    void render(Graphics& gfx) override;
    bool onKeyEvent(PhoneKey key, bool isPressed) override;

    const char* getLeftSoftkeyLabel() const override;
    const char* getRightSoftkeyLabel() const override;

private:
    void renderTabs(Graphics& gfx, int topY);
    void renderClock(Graphics& gfx, int topY, int height);
    void renderStopwatch(Graphics& gfx, int topY, int height);

    ClockTab activeTab{ClockTab::DIGITAL_CLOCK};
    bool is24HourFormat{true};

    // Stopwatch state
    bool stopwatchRunning{false};
    uint64_t stopwatchElapsedMs{0};
    uint64_t stopwatchLastTickMs{0};
};
