#pragma once
#include <string>

struct _lv_obj_t;
typedef struct _lv_obj_t lv_obj_t;

class StatusBar {
public:
    void init(lv_obj_t* parent);
    void updateClock(const std::string& timeStr);
    void updateBattery(int percentage, bool isCharging);
    void updateCellularSignal(int bars); // 0 to 4
    void updateWifiStatus(bool isConnected, bool isApMode);
    void setCarrierName(const std::string& name);

private:
    lv_obj_t* container{nullptr};
    lv_obj_t* labelCarrier{nullptr};
    lv_obj_t* labelTime{nullptr};
    lv_obj_t* iconBattery{nullptr};
    lv_obj_t* iconSignal{nullptr};
    lv_obj_t* iconWifi{nullptr};
};
