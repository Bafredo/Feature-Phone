#include "wifi_app.h"
#include "graphics.h"
#include "theme.h"
#include <iostream>

WifiApp::WifiApp() {
    networks = {
        {"ZeroPhone-HQ", -52, true},
        {"Guest-WiFi",   -68, false},
        {"Phone-Tether", -75, false},
        {"Cafe-Free",    -88, false}
    };
}

void WifiApp::onLaunch() {
    activeTab = WifiTab::STATION_CLIENT;
    selectedNetworkIdx = 0;
}

void WifiApp::onClose() {
    selectedNetworkIdx = 0;
}

const char* WifiApp::getLeftSoftkeyLabel() const {
    if (activeTab == WifiTab::STATION_CLIENT) {
        if (!networks.empty() && networks[selectedNetworkIdx].connected) {
            return "Disconnect";
        }
        return "Connect";
    } else {
        return hotspotActive ? "Stop AP" : "Start AP";
    }
}

bool WifiApp::onKeyEvent(PhoneKey key, bool isPressed) {
    if (!isPressed) return false;

    // Carousel tab switching with Left/Right arrows
    if (key == PhoneKey::NAV_RIGHT || key == PhoneKey::NAV_LEFT) {
        activeTab = (activeTab == WifiTab::STATION_CLIENT) ? WifiTab::HOTSPOT_AP : WifiTab::STATION_CLIENT;
        return true;
    }

    if (activeTab == WifiTab::STATION_CLIENT) {
        if (key == PhoneKey::NAV_DOWN) {
            if (selectedNetworkIdx + 1 < static_cast<int>(networks.size())) {
                selectedNetworkIdx++;
                return true;
            }
        } else if (key == PhoneKey::NAV_UP) {
            if (selectedNetworkIdx > 0) {
                selectedNetworkIdx--;
                return true;
            }
        } else if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
            // Connect to selected network
            for (size_t i = 0; i < networks.size(); i++) {
                networks[i].connected = (static_cast<int>(i) == selectedNetworkIdx);
            }
            std::cout << "[WifiApp] Connected to network: " << networks[selectedNetworkIdx].ssid << std::endl;
            return true;
        }
    } else if (activeTab == WifiTab::HOTSPOT_AP) {
        if (key == PhoneKey::NAV_CENTER || key == PhoneKey::SOFTKEY_LEFT) {
            hotspotActive = !hotspotActive;
            std::cout << "[WifiApp] Hotspot toggled -> " << (hotspotActive ? "ACTIVE" : "INACTIVE") << std::endl;
            return true;
        }
    }

    return false;
}

void WifiApp::render(Graphics& gfx) {
    int appTop = Theme::STATUS_BAR_HEIGHT;
    int appHeight = Theme::SCREEN_HEIGHT - Theme::STATUS_BAR_HEIGHT - Theme::SOFTKEY_BAR_HEIGHT;

    gfx.fillRect(0, appTop, Theme::SCREEN_WIDTH, appHeight, Theme::COLOR_BG_CANVAS);

    renderTabs(gfx, appTop);

    int contentY = appTop + 26;
    int contentH = appHeight - 26;

    if (activeTab == WifiTab::STATION_CLIENT) {
        renderStationMode(gfx, contentY, contentH);
    } else {
        renderHotspotMode(gfx, contentY, contentH);
    }
}

void WifiApp::renderTabs(Graphics& gfx, int topY) {
    const char* tabs[2] = {"Station (Client)", "Hotspot (AP)"};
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

void WifiApp::renderStationMode(Graphics& gfx, int topY, int /*height*/) {
    // Current IP status box
    int bannerY = topY + 6;
    gfx.fillRoundedRect(10, bannerY, Theme::SCREEN_WIDTH - 20, 32, 4, 0x141414);
    gfx.drawRoundedRect(10, bannerY, Theme::SCREEN_WIDTH - 20, 32, 4, 0x2A2A2A, 1);

    gfx.drawText(18, bannerY + 6, "IP: " + connectedIp, 0x50DC78, FontSize::SMALL);
    gfx.drawText(18, bannerY + 18, "Status: Online (wlan0)", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);

    // Header label
    gfx.drawText(12, bannerY + 40, "Available Networks", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);

    // List of networks
    int itemY = bannerY + 54;
    for (size_t i = 0; i < networks.size(); i++) {
        const auto& net = networks[i];
        bool isSelected = (static_cast<int>(i) == selectedNetworkIdx);

        uint32_t bg = isSelected ? 0x202020 : 0x121212;
        uint32_t bd = isSelected ? 0xFFFFFF : 0x242424;

        gfx.fillRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 36, 4, bg);
        gfx.drawRoundedRect(10, itemY, Theme::SCREEN_WIDTH - 20, 36, 4, bd, isSelected ? 2 : 1);

        // Network SSID
        gfx.drawText(20, itemY + 6, net.ssid, Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);

        // Connected tag or signal
        if (net.connected) {
            gfx.drawText(20, itemY + 22, "Connected", 0x50DC78, FontSize::SMALL);
        } else {
            std::string sigStr = std::to_string(net.signal) + " dBm";
            gfx.drawText(20, itemY + 22, sigStr, Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
        }

        // Signal icon bars on right
        int sigX = Theme::SCREEN_WIDTH - 36;
        int sigY = itemY + 14;
        for (int b = 0; b < 3; b++) {
            int bh = (b + 1) * 4;
            gfx.fillRect(sigX + b * 4, sigY + (12 - bh), 3, bh, 0x50DC78);
        }

        itemY += 42;
    }

    int hintY = topY + 235;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH, "Press OK to Connect", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
}

void WifiApp::renderHotspotMode(Graphics& gfx, int topY, int /*height*/) {
    // Status Card
    int cardY = topY + 16;
    int cardW = Theme::SCREEN_WIDTH - 24;
    gfx.fillRoundedRect(12, cardY, cardW, 190, 6, 0x141414);
    gfx.drawRoundedRect(12, cardY, cardW, 190, 6, hotspotActive ? 0x50DC78 : 0x333333, hotspotActive ? 2 : 1);

    // Hotspot status pill
    int pillY = cardY + 14;
    uint32_t pillBg = hotspotActive ? 0x2E7D32 : 0x262626;
    uint32_t pillText = hotspotActive ? 0xFFFFFF : Theme::COLOR_TEXT_MUTED;
    gfx.fillRoundedRect(24, pillY, cardW - 24, 22, 4, pillBg);
    gfx.drawTextCentered(24, pillY + 5, cardW - 24, hotspotActive ? "AP ACTIVE / BROADCASTING" : "AP STOPPED", pillText, FontSize::SMALL);

    // Hotspot Details
    int detY = cardY + 50;
    gfx.drawText(24, detY, "Hotspot SSID:", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    gfx.drawText(24, detY + 14, "FeaturePhone-AP", Theme::COLOR_TEXT_PRIMARY, FontSize::MEDIUM);

    gfx.drawText(24, detY + 36, "Password:", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    gfx.drawText(24, detY + 50, "zerophone123", 0x50DC78, FontSize::MEDIUM);

    gfx.drawText(24, detY + 72, "Gateway IP:", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    gfx.drawText(24, detY + 86, "192.168.4.1", Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);

    gfx.drawText(24, detY + 104, "Direct SSH:", Theme::COLOR_TEXT_MUTED, FontSize::SMALL);
    gfx.drawText(24, detY + 118, "ssh root@192.168.4.1", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);

    int hintY = topY + 235;
    gfx.drawTextCentered(0, hintY, Theme::SCREEN_WIDTH, "Press OK to Toggle Hotspot", Theme::COLOR_TEXT_SECONDARY, FontSize::SMALL);
}
