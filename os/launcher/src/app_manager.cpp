#include "app_manager.h"
#include <iostream>

AppManager& AppManager::getInstance() {
    static AppManager instance;
    return instance;
}

void AppManager::registerApp(std::shared_ptr<App> app) {
    if (!app) return;
    registeredApps.push_back(app);
}

std::shared_ptr<App> AppManager::getApp(const std::string& appId) const {
    for (const auto& app : registeredApps) {
        if (app->getId() == appId) {
            return app;
        }
    }
    return nullptr;
}

bool AppManager::launchApp(const std::string& appId) {
    auto app = getApp(appId);
    if (!app) {
        std::cerr << "[AppManager] App not found: " << appId << std::endl;
        return false;
    }

    // Clear any previous stack so apps start completely fresh
    returnToHome();

    std::cout << "[AppManager] Launching: " << app->getTitle() << std::endl;
    app->onLaunch();
    backStack.push(app);
    return true;
}

bool AppManager::closeCurrentApp() {
    if (backStack.empty()) return false;

    // Leaving an app removes it entirely from the backstack
    while (!backStack.empty()) {
        auto currentApp = backStack.top();
        std::cout << "[AppManager] Closed & removed from backstack: " << currentApp->getTitle() << std::endl;
        currentApp->onClose();
        backStack.pop();
    }
    return true;
}

void AppManager::returnToHome() {
    while (!backStack.empty()) {
        auto currentApp = backStack.top();
        currentApp->onClose();
        backStack.pop();
    }
}

App* AppManager::getForegroundApp() const {
    if (backStack.empty()) return nullptr;
    return backStack.top().get();
}

bool AppManager::isHomeActive() const {
    return backStack.empty();
}

bool AppManager::dispatchKeyEvent(PhoneKey key, bool isPressed) {
    App* fgApp = getForegroundApp();
    if (!fgApp) return false;

    // Check if the foreground app consumes the key event
    if (fgApp->onKeyEvent(key, isPressed)) {
        return true;
    }

    // Default fallback: Back button or End key exits the app and clears backstack
    if (isPressed) {
        if (key == PhoneKey::SOFTKEY_RIGHT) {
            closeCurrentApp();
            return true;
        } else if (key == PhoneKey::KEY_END) {
            returnToHome();
            return true;
        }
    }
    return false;
}

void AppManager::render(Graphics& gfx) {
    App* fgApp = getForegroundApp();
    if (fgApp) {
        fgApp->render(gfx);
    }
}
