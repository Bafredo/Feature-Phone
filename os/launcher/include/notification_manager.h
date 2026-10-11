#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

enum class NotificationType {
    MISSED_CALL,
    SMS,
    EMAIL,
    USSD_POPUP,
    STK_PROMPT,     // SIM Toolkit (e.g. M-Pesa / Carrier service alert)
    SYSTEM_INFO
};

struct Notification {
    uint32_t id;
    NotificationType type;
    std::string title;
    std::string message;
    std::string sender;
    uint64_t timestamp;
    bool isUrgent;          // If true, triggers immediate modal/toast
    std::string actionApp;  // App to launch on "View" (e.g., "sms", "calls", "stk")
};

class NotificationManager {
public:
    static NotificationManager& getInstance();

    // Notification Feed
    uint32_t postNotification(const Notification& notif);
    void dismissNotification(uint32_t id);
    void clearAll();
    const std::vector<Notification>& getNotifications() const;

    // Badge counts on Launcher 3x3 App Tiles (e.g., "sms" -> 2 unread)
    int getBadgeCount(const std::string& appId) const;
    void setBadgeCount(const std::string& appId, int count);

    // Status bar summary flags
    bool hasUnreadSms() const;
    bool hasMissedCalls() const;
    bool hasUnreadEmail() const;
    bool hasStkPrompt() const;

    // Toast / Banner handling
    void showToast(const std::string& title, const std::string& message, int durationMs = 3000);

private:
    NotificationManager() = default;
    std::vector<Notification> notifications;
    uint32_t nextId{1};
};
