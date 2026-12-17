#pragma once

#include "events/events.h"
#include "task.h"

class PowerTask : public Task<PowerTask>
{
    friend class Task<PowerTask>;

public:
    explicit PowerTask(const uint8_t task_core);

    void setSharedEventsQueue(QueueHandle_t shared_events_queue);

protected:
    void run();

private:
    void publishEvent(EventType type);

    QueueHandle_t shared_events_queue_ = nullptr;
};
