#pragma once
#include "app.h"
#include <vector>
#include <memory>
#include <stack>
#include <string>

class Graphics;

class AppManager {
public:
    static AppManager& getInstance();

    void registerApp(std::shared_ptr<App> app);
    std::shared_ptr<App> getApp(const std::string& appId) const;

    bool launchApp(const std::string& appId);
    bool closeCurrentApp();
    void returnToHome();

    App* getForegroundApp() const;
    bool isHomeActive() const;

    bool dispatchKeyEvent(PhoneKey key, bool isPressed);
    void render(Graphics& gfx);

private:
    AppManager() = default;
    std::vector<std::shared_ptr<App>> registeredApps;
    std::stack<std::shared_ptr<App>> backStack;
};
