#include "fuel_gauge_task.h"

#if SK_FUEL_GAUGE

#include <BQ27427.h>

#include "app_config.h"
#include "i2c_bus.h"
#include "semaphore_guard.h"

namespace
{
constexpr uint16_t EXPECTED_BQ27427_DEVICE_ID = 0x0427;
constexpr uint32_t POLL_INTERVAL_MS = 1000;
constexpr uint32_t RETRY_INTERVAL_MS = 5000;
}

FuelGaugeTask::FuelGaugeTask(const uint8_t task_core)
    : Task("FuelGauge", 1024 * 4, 1, task_core)
{
}

void FuelGaugeTask::run()
{
    BQ27427 gauge;

    while (true)
    {
        bool initialized;
        {
            SemaphoreGuard lock(i2c_bus_mutex);
            initialized = gauge.begin(PIN_SDA, PIN_SCL);
        }

        if (initialized)
        {
            break;
        }

        LOGE("Failed to initialize BQ27427 fuel gauge; retrying");
        vTaskDelay(pdMS_TO_TICKS(RETRY_INTERVAL_MS));
    }

    bool has_previous_percentage = false;
    uint8_t previous_percentage = 0;

    while (true)
    {
        BatteryInfo battery_info = {};
        uint16_t percentage = 0;
        uint16_t voltage_mv = 0;
        uint16_t remaining_capacity = 0;
        uint16_t full_capacity = 0;
        int16_t current_ma = 0;
        bool reading_valid = false;

        {
            SemaphoreGuard lock(i2c_bus_mutex);
            reading_valid = gauge.deviceType() == EXPECTED_BQ27427_DEVICE_ID;
            if (reading_valid)
            {
                percentage = gauge.soc(FILTERED);
                voltage_mv = gauge.voltage();
                remaining_capacity = gauge.capacity(REMAIN);
                full_capacity = gauge.capacity(FULL);
                current_ma = gauge.current(AVG);
                reading_valid =
                    gauge.deviceType() == EXPECTED_BQ27427_DEVICE_ID &&
                    percentage <= 100 && voltage_mv > 0;
                if (reading_valid && percentage <= 1)
                {
                    reading_valid = gauge.soc(FILTERED) == percentage;
                }
            }
        }

        if (!reading_valid)
        {
            LOGW("Unable to read BQ27427 fuel gauge");
            vTaskDelay(pdMS_TO_TICKS(RETRY_INTERVAL_MS));
            continue;
        }

        battery_info.percentage = percentage > 100 ? 100 : percentage;
        battery_info.charging = current_ma > 0;
        battery_info.seconds_until_empty = -1;
        battery_info.seconds_until_full = -1;

        if (current_ma < 0)
        {
            const uint32_t discharge_current_ma = -(int32_t)current_ma;
            const uint64_t seconds =
                (uint64_t)remaining_capacity * 3600 / discharge_current_ma;
            battery_info.seconds_until_empty =
                seconds > INT32_MAX ? INT32_MAX : (int32_t)seconds;
        }
        else if (current_ma > 0 && full_capacity > 0)
        {
            const uint32_t capacity_to_charge =
                full_capacity > remaining_capacity
                    ? full_capacity - remaining_capacity
                    : 0;
            const uint64_t seconds =
                (uint64_t)capacity_to_charge * 3600 / current_ma;
            battery_info.seconds_until_full =
                seconds > INT32_MAX ? INT32_MAX : (int32_t)seconds;
        }

        if (!has_previous_percentage)
        {
            battery_info.delta = 0;
            publishBatteryInfo(battery_info);
            previous_percentage = battery_info.percentage;
            has_previous_percentage = true;
        }
        else
        {
            const uint8_t target_percentage = battery_info.percentage;
            bool percentage_changed = false;
            while (previous_percentage != target_percentage)
            {
                percentage_changed = true;
                battery_info.delta =
                    target_percentage > previous_percentage ? 1 : -1;
                previous_percentage =
                    static_cast<uint8_t>(previous_percentage + battery_info.delta);
                battery_info.percentage = previous_percentage;
                publishBatteryInfo(battery_info);
            }

            if (!percentage_changed)
            {
                battery_info.delta = 0;
                publishBatteryInfo(battery_info);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(POLL_INTERVAL_MS));
    }
}

void FuelGaugeTask::setSharedEventsQueue(QueueHandle_t shared_events_queue)
{
    shared_events_queue_ = shared_events_queue;
}

void FuelGaugeTask::publishBatteryInfo(const BatteryInfo &battery_info)
{
    if (shared_events_queue_ == nullptr)
    {
        LOGE("Cannot publish battery state: shared event queue is not set");
        return;
    }

    WiFiEvent event = {};
    event.type = SK_BATTERY_STATE_CHANGED;
    event.body.battery_info = battery_info;
    event.sent_at = millis();

    if (xQueueSendToBack(shared_events_queue_, &event, portMAX_DELAY) != pdTRUE)
    {
        LOGE("Failed to queue battery state event");
    }
}

#endif
