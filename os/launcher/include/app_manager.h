#pragma once
#include "app.h"
#include <vector>
#include <memory>
#include <stack>

class AppManager {
public:
    static AppManager& getInstance();

    void registerApp(std::shared_ptr<App> app);
    const std::vector<std::shared_ptr<App>>& getRegisteredApps() const;

    bool launchApp(const std::string& appId);
    bool closeCurrentApp();
    void returnToHome();

    App* getForegroundApp() const;
    bool isHomeActive() const;

    bool dispatchKeyEvent(KeyCode key, bool isPressed);

private:
    AppManager() = default;
    std::vector<std::shared_ptr<App>> registeredApps;
    std::stack<std::shared_ptr<App>> backStack;
};
