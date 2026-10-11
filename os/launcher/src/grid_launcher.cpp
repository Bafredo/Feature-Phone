#include "grid_launcher.h"
#include "theme.h"
#include <algorithm>

GridLauncher::GridLauncher() {
    initDefaultItems();
}

void GridLauncher::initDefaultItems() {
    items = {
        // --- Page 1 (9 items) ---
        {"calls",      "Calls",      IconType::CALLS,      0},
        {"sms",        "SMS",        IconType::SMS,        1}, // 1 unread message badge
        {"contacts",   "Contacts",   IconType::CONTACTS,   0},
        {"email",      "Email",      IconType::EMAIL,      0},
        {"internet",   "Internet",   IconType::INTERNET,   0},
        {"calculator", "Calculator", IconType::CALCULATOR, 0},
        {"clock",      "Clock",      IconType::CLOCK,      0},
        {"alarms",     "Alarms",     IconType::ALARMS,     0},
        {"settings",   "Settings",   IconType::SETTINGS,   0},

        // --- Page 2 (4 items, horizontal scrollable) ---
        {"wifi",       "Wi-Fi",      IconType::WIFI,       0},
        {"stk",        "SIM Apps",   IconType::STK,        0},
        {"files",      "Files",      IconType::FILES,      0},
        {"music",      "Music",      IconType::MUSIC,      0}
    };
    focusedIndex = 0; // Starts focused on "Calls"
}

void GridLauncher::addItem(const LauncherItem& item) {
    items.push_back(item);
}

void GridLauncher::moveFocus(int deltaRow, int deltaCol) {
    if (items.empty()) return;

    int totalPages = getTotalPages();
    int curPage = getCurrentPage();
    int idxInPage = focusedIndex % 9;
    int curRow = idxInPage / 3;
    int curCol = idxInPage % 3;

    if (deltaCol > 0) { // Moving Right
        if (curCol < 2 && (focusedIndex + 1) < static_cast<int>(items.size()) && ((focusedIndex + 1) / 9 == curPage)) {
            focusedIndex++;
        } else {
            // Horizontal scroll to Next Page
            int nextPage = (curPage + 1) % totalPages;
            int targetIdx = nextPage * 9 + curRow * 3 + 0;
            if (targetIdx >= static_cast<int>(items.size())) {
                targetIdx = static_cast<int>(items.size()) - 1;
            }
            focusedIndex = targetIdx;
        }
    } else if (deltaCol < 0) { // Moving Left
        if (curCol > 0) {
            focusedIndex--;
        } else {
            // Horizontal scroll to Previous Page
            int prevPage = (curPage - 1 + totalPages) % totalPages;
            int targetIdx = prevPage * 9 + curRow * 3 + 2;
            while (targetIdx >= static_cast<int>(items.size())) {
                targetIdx--;
            }
            focusedIndex = targetIdx;
        }
    }

    if (deltaRow > 0) { // Moving Down
        int targetIdx = focusedIndex + 3;
        if (curRow < 2 && targetIdx < static_cast<int>(items.size()) && (targetIdx / 9 == curPage)) {
            focusedIndex = targetIdx;
        } else {
            // Wrap to top row of current page
            focusedIndex = curPage * 9 + curCol;
            if (focusedIndex >= static_cast<int>(items.size())) {
                focusedIndex = static_cast<int>(items.size()) - 1;
            }
        }
    } else if (deltaRow < 0) { // Moving Up
        if (curRow > 0) {
            focusedIndex -= 3;
        } else {
            // Wrap to bottom row of current page
            int targetIdx = curPage * 9 + 2 * 3 + curCol;
            while (targetIdx >= static_cast<int>(items.size())) {
                targetIdx -= 3;
            }
            focusedIndex = targetIdx;
        }
    }
}

const LauncherItem& GridLauncher::getFocusedItem() const {
    return items[focusedIndex];
}

void GridLauncher::setBadge(const std::string& id, int count) {
    for (auto& item : items) {
        if (item.id == id) {
            item.badgeCount = count;
            break;
        }
    }
}

void GridLauncher::render(Graphics& gfx, const std::string& timeText) {
    // 1. Large Clock Centered
    gfx.drawTextCentered(0, 36, Theme::SCREEN_WIDTH, timeText, Theme::COLOR_TEXT_PRIMARY, FontSize::LARGE);

    // 2. Active Page Calculation
    int curPage = getCurrentPage();
    int totalPages = getTotalPages();
    int startIdx = curPage * 9;
    int endIdx = std::min(static_cast<int>(items.size()), startIdx + 9);

    // 3. Render 3x3 App Grid for Current Page
    for (int i = startIdx; i < endIdx; i++) {
        const auto& item = items[i];
        int posInPage = i - startIdx;
        int row = posInPage / Theme::GRID_COLS;
        int col = posInPage % Theme::GRID_COLS;

        int x = Theme::GRID_MARGIN_X + col * (Theme::TILE_WIDTH + Theme::GRID_GAP_X);
        int y = Theme::GRID_START_Y + row * (Theme::TILE_HEIGHT + Theme::GRID_GAP_Y);
        bool isFocused = (i == focusedIndex);

        // Tile background & border
        if (isFocused) {
            gfx.fillRoundedRect(x, y, Theme::TILE_WIDTH, Theme::TILE_HEIGHT,
                                Theme::TILE_RADIUS, Theme::COLOR_TILE_FOCUSED_BG);
            gfx.drawRoundedRect(x, y, Theme::TILE_WIDTH, Theme::TILE_HEIGHT,
                                Theme::TILE_RADIUS, Theme::COLOR_TILE_FOCUSED_BD, 2);
        } else {
            gfx.fillRoundedRect(x, y, Theme::TILE_WIDTH, Theme::TILE_HEIGHT,
                                Theme::TILE_RADIUS, Theme::COLOR_TILE_BG);
            gfx.drawRoundedRect(x, y, Theme::TILE_WIDTH, Theme::TILE_HEIGHT,
                                Theme::TILE_RADIUS, Theme::COLOR_TILE_BORDER, 1);
        }

        // 24x24 Bitmap Icon
        int ic_x = x + Theme::TILE_WIDTH / 2;
        int ic_y = y + 21;
        uint32_t iconColor = isFocused ? Theme::COLOR_TEXT_PRIMARY : 0xE0E0E0;
        gfx.drawIcon(item.icon, ic_x, ic_y, iconColor);

        // Label below icon
        gfx.drawTextCentered(x, y + 43, Theme::TILE_WIDTH, item.title,
                             Theme::COLOR_TEXT_PRIMARY, FontSize::SMALL);

        // Notification Badge bubble (top-right of tile)
        if (item.badgeCount > 0) {
            int badge_x = x + Theme::TILE_WIDTH - 12;
            int badge_y = y + 4;
            gfx.fillCircle(badge_x, badge_y + 4, 5, 0xE53935); // Crimson red badge
            gfx.drawText(badge_x - 2, badge_y, std::to_string(item.badgeCount), 0xFFFFFF, FontSize::SMALL);
        }
    }

    // 4. Page Indicator Dots (Horizontal pagination)
    if (totalPages > 1) {
        int dotRadius = 2;
        int dotGap = 8;
        int totalDotsWidth = totalPages * (dotRadius * 2) + (totalPages - 1) * dotGap;
        int startDotX = (Theme::SCREEN_WIDTH - totalDotsWidth) / 2;
        int dotY = 284;

        for (int p = 0; p < totalPages; p++) {
            int cx = startDotX + p * (dotRadius * 2 + dotGap) + dotRadius;
            if (p == curPage) {
                gfx.fillCircle(cx, dotY, dotRadius + 1, Theme::COLOR_TEXT_PRIMARY); // Active dot
            } else {
                gfx.fillCircle(cx, dotY, dotRadius, 0x404040); // Inactive dot
            }
        }
    }
}
