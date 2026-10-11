#pragma once
#include "app.h"
#include <vector>
#include <memory>

struct _lv_obj_t;
typedef struct _lv_obj_t lv_obj_t;

struct AppTile {
    std::shared_ptr<App> app;
    lv_obj_t* cardObj{nullptr};
    lv_obj_t* iconObj{nullptr};
    lv_obj_t* labelObj{nullptr};
};

class GridLauncher {
public:
    void init(lv_obj_t* parent, const std::vector<std::shared_ptr<App>>& apps);
    void moveFocus(int deltaRow, int deltaCol);
    std::shared_ptr<App> getSelectedApp() const;
    void setVisible(bool visible);

private:
    void updateFocusVisuals();

    lv_obj_t* container{nullptr};
    std::vector<AppTile> tiles;
    int focusedIndex{0};
};
