#include "battery.h"

#include <cstdio>

namespace
{
void formatEstimate(int32_t seconds, char *buffer, size_t buffer_size)
{
    if (seconds < 0)
    {
        snprintf(buffer, buffer_size, "Unavailable");
        return;
    }

    const uint32_t total_minutes = static_cast<uint32_t>(seconds) / 60;
    snprintf(
        buffer,
        buffer_size,
        "%lu h %02lu min",
        static_cast<unsigned long>(total_minutes / 60),
        static_cast<unsigned long>(total_minutes % 60));
}
}

BatteryApp::BatteryApp(SemaphoreHandle_t mutex) : App(mutex)
{
    strncpy(app_id, APP_SLUG_BATTERY, sizeof(app_id) - 1);
    strncpy(entity_id, APP_SLUG_BATTERY, sizeof(entity_id) - 1);
    strncpy(friendly_name, "Battery", sizeof(friendly_name) - 1);

    motor_config = PB_SmartKnobConfig{
        0,
        0,
        0,
        0,
        -1,
        25 * PI / 180,
        2,
        1,
        0.55,
        "",
        0,
        {},
        0,
        20,
    };
    strncpy(motor_config.id, app_id, sizeof(motor_config.id) - 1);

    LV_IMG_DECLARE(x80_outlet_filled);
    LV_IMG_DECLARE(x40_outlet_filled);
    big_icon = x80_outlet_filled;
    small_icon = x40_outlet_filled;

    next_ = MENU;
    initScreen();
}

void BatteryApp::initScreen()
{
    SemaphoreGuard lock(mutex_);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Battery");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);

    percentage_label_ = lv_label_create(screen);
    lv_label_set_text(percentage_label_, "--%");
    lv_obj_align(percentage_label_, LV_ALIGN_CENTER, 0, -35);

    status_label_ = lv_label_create(screen);
    lv_label_set_text(status_label_, "Waiting for fuel gauge");
    lv_obj_set_width(status_label_, LV_HOR_RES - 24);
    lv_obj_set_style_text_align(status_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(status_label_, LV_ALIGN_CENTER, 0, 5);

    estimate_label_ = lv_label_create(screen);
    lv_label_set_long_mode(estimate_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(estimate_label_, LV_HOR_RES - 24);
    lv_label_set_text(estimate_label_, "Time estimates unavailable");
    lv_obj_set_style_text_align(estimate_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(estimate_label_, LV_ALIGN_CENTER, 0, 48);
}

void BatteryApp::updateBatteryInfo(const BatteryInfo &battery_info, bool available)
{
    SemaphoreGuard lock(mutex_);

    if (!available)
    {
        lv_label_set_text(percentage_label_, "--%");
        lv_label_set_text(status_label_, "Waiting for fuel gauge");
        lv_label_set_text(estimate_label_, "Time estimates unavailable");
        return;
    }

    char time_until_empty[32];
    char time_until_full[32];
    formatEstimate(
        battery_info.seconds_until_empty,
        time_until_empty,
        sizeof(time_until_empty));
    formatEstimate(
        battery_info.seconds_until_full,
        time_until_full,
        sizeof(time_until_full));

    lv_label_set_text_fmt(
        percentage_label_,
        "%u%%",
        static_cast<unsigned int>(battery_info.percentage));
    if (battery_info.delta == 0)
    {
        lv_label_set_text_fmt(
            status_label_,
            "%s | unchanged",
            battery_info.charging ? "Charging" : "Discharging");
    }
    else
    {
        lv_label_set_text_fmt(
            status_label_,
            "%s | %+d%%",
            battery_info.charging ? "Charging" : "Discharging",
            static_cast<int>(battery_info.delta));
    }
    lv_label_set_text_fmt(
        estimate_label_,
        "Time to empty: %s\nTime to full: %s",
        time_until_empty,
        time_until_full);
}
