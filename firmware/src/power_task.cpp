#include "power_task.h"

namespace
{
constexpr gpio_num_t POWER_ENABLE_PIN = GPIO_NUM_47;
constexpr gpio_num_t POWER_BUTTON_PIN = GPIO_NUM_45;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
constexpr uint32_t SHUTDOWN_HOLD_MS = 1000;
constexpr uint32_t SHUTDOWN_GRACE_MS = 200;
}

PowerTask::PowerTask(const uint8_t task_core)
    : Task("Power", 1024 * 2, 1, task_core)
{
}

void PowerTask::run()
{
    gpio_set_direction(POWER_ENABLE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(POWER_ENABLE_PIN, 1);

    gpio_set_direction(POWER_BUTTON_PIN, GPIO_MODE_INPUT);
    gpio_set_pull_mode(POWER_BUTTON_PIN, GPIO_PULLUP_ONLY);

    bool raw_pressed = gpio_get_level(POWER_BUTTON_PIN) == 0;
    bool button_pressed = false;
    uint32_t raw_state_changed_at = millis();
    uint32_t raw_pressed_at = raw_state_changed_at;
    uint32_t button_pressed_at = 0;

    while (true)
    {
        if (ulTaskNotifyTake(pdTRUE, 0) > 0)
        {
            performShutdown();
        }

        const uint32_t now = millis();
        const bool current_raw_pressed = gpio_get_level(POWER_BUTTON_PIN) == 0;

        if (current_raw_pressed != raw_pressed)
        {
            raw_pressed = current_raw_pressed;
            raw_state_changed_at = now;
            if (raw_pressed)
            {
                raw_pressed_at = now;
            }
        }

        if (raw_pressed != button_pressed &&
            now - raw_state_changed_at >= BUTTON_DEBOUNCE_MS)
        {
            button_pressed = raw_pressed;
            if (button_pressed)
            {
                button_pressed_at = raw_pressed_at;
            }
            else if (raw_state_changed_at - button_pressed_at < SHUTDOWN_HOLD_MS)
            {
                publishEvent(SK_POWER_BUTTON_PRESSED);
            }
        }

        if (button_pressed && raw_pressed &&
            now - button_pressed_at >= SHUTDOWN_HOLD_MS)
        {
            performShutdown();
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void PowerTask::setSharedEventsQueue(QueueHandle_t shared_events_queue)
{
    shared_events_queue_ = shared_events_queue;
}

void PowerTask::setBatteryCharging(bool charging)
{
    battery_charging_ = charging;
}

void PowerTask::requestShutdown()
{
    TaskHandle_t task_handle = getHandle();
    if (task_handle == nullptr)
    {
        LOGE("Cannot request shutdown before PowerTask starts");
        return;
    }

    if (xTaskNotifyGive(task_handle) != pdPASS)
    {
        LOGE("Failed to notify PowerTask of shutdown request");
    }
}

void PowerTask::performShutdown()
{
    publishEvent(SK_SHUTDOWN);
    vTaskDelay(pdMS_TO_TICKS(SHUTDOWN_GRACE_MS));

    if (battery_charging_)
    {
        // ESP.restart() reboots the MCU without clearing NVS/configuration.
        LOGI("Battery is charging; rebooting ESP");
        ESP.restart();
    }

    gpio_set_level(POWER_ENABLE_PIN, 0);
    vTaskDelete(nullptr);
}

void PowerTask::publishEvent(EventType type)
{
    if (shared_events_queue_ == nullptr)
    {
        LOGE("Cannot publish power event: shared event queue is not set");
        return;
    }

    WiFiEvent event = {};
    event.type = type;
    event.sent_at = millis();
    const TickType_t wait_time = type == SK_SHUTDOWN ? portMAX_DELAY : 0;
    if (xQueueSendToBack(shared_events_queue_, &event, wait_time) != pdTRUE)
    {
        LOGW("Power event queue is full; event %d was dropped", type);
    }
}
