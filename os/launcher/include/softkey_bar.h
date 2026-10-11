#pragma once
#include <string>
#include "graphics.h"

class SoftkeyBar {
public:
    SoftkeyBar();

    void render(Graphics& gfx);
    void setLabels(const std::string& left, const std::string& right);
    void setLeftLabel(const std::string& left);
    void setRightLabel(const std::string& right);

private:
    std::string leftLabel{"Select"};
    std::string rightLabel{"Back"};
};
