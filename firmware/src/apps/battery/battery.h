#pragma once

#include "../app.h"

class BatteryApp : public App
{
public:
    explicit BatteryApp(SemaphoreHandle_t mutex);

    void updateBatteryInfo(const BatteryInfo &battery_info, bool available) override;

private:
    void initScreen();

    lv_obj_t *percentage_label_ = nullptr;
    lv_obj_t *status_label_ = nullptr;
    lv_obj_t *estimate_label_ = nullptr;
};
