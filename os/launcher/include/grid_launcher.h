#pragma once
#include "app.h"
#include "graphics.h"
#include <string>
#include <vector>

struct LauncherItem {
    std::string id;
    std::string title;
    IconType icon;
    int badgeCount{0};
};

class GridLauncher {
  public:
    GridLauncher();

    void initDefaultItems();
    void render(Graphics &gfx, const std::string &timeText);

    void moveFocus(int deltaRow, int deltaCol);
    int getFocusedIndex() const {
        return focusedIndex;
    }
    int getCurrentPage() const {
        return focusedIndex / 9;
    }
    int getTotalPages() const {
        return std::max(1, static_cast<int>((items.size() + 8) / 9));
    }
    const LauncherItem &getFocusedItem() const;

    void removeItem(const std::string &id);
    void addItem(const LauncherItem &item);
    void setBadge(const std::string &id, int count);

  private:
    std::vector<LauncherItem> items;
    int focusedIndex{0};
};
