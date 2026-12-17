#pragma once

#include "events/events.h"
#include "task.h"

#ifndef SK_FUEL_GAUGE
#define SK_FUEL_GAUGE 0
#endif

#if SK_FUEL_GAUGE
class FuelGaugeTask : public Task<FuelGaugeTask>
{
    friend class Task<FuelGaugeTask>;

public:
    explicit FuelGaugeTask(const uint8_t task_core);
    void setSharedEventsQueue(QueueHandle_t shared_events_queue);

protected:
    void run();

private:
    void publishBatteryInfo(const BatteryInfo &battery_info);

    QueueHandle_t shared_events_queue_ = nullptr;
};
#endif
