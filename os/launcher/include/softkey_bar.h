#pragma once
#include <string>

struct _lv_obj_t;
typedef struct _lv_obj_t lv_obj_t;

class SoftkeyBar {
public:
    void init(lv_obj_t* parent);
    void setLabels(const std::string& leftLabel, const std::string& rightLabel);
    void setLeftLabel(const std::string& label);
    void setRightLabel(const std::string& label);

private:
    lv_obj_t* container{nullptr};
    lv_obj_t* labelLeft{nullptr};
    lv_obj_t* labelRight{nullptr};
};
