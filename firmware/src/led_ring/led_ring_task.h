#pragma once

// LED-ring task interface for addressable-ring color and brightness updates.

#if SK_LEDS

#include "../task.h"
#include "../app_config.h"

const uint8_t total_effects = 8;

struct EffectStatus
{
    uint8_t percent;
    unsigned long last_updated_ms;
};

enum EffectType
{
    SNAKE = 0,
    STATIC_COLOR = 1,
    LIGHT_HOUSE = 2,
    TRAIL = 3,
    FADE_IN = 4,
    FADE_OUT = 5,
    LEDS_OFF = 6,
    TO_BRIGHTNESS = 7
};

struct EffectSettings
{
    EffectType effect_type;
    uint8_t effect_start_pixel;
    uint8_t effect_end_pixel;
    uint8_t effect_accent_pixel;
    uint32_t effect_main_color;
    uint32_t effect_accent_color;
    uint8_t effect_brightness;
    SETTINGS_LedRing led_ring_settings;
};

class LedRingTask : public Task<LedRingTask>
{
    friend class Task<LedRingTask>; // Allow base Task to invoke protected run()

public:
    LedRingTask(const uint8_t task_core);
    ~LedRingTask();
    void setEffect(EffectSettings effect_settings);
    void showBatteryLevel(uint8_t percentage, uint32_t duration_ms, bool flash = false);

protected:
    void
    run();

private:
    QueueHandle_t render_effect_queue_;

    SemaphoreHandle_t mutex_;

    uint32_t effect_timeout_ms;
    unsigned long effect_expiration_ms;
    EffectSettings effect_settings;

    EffectSettings old_effect_settings;

    EffectStatus effect_statuses[total_effects];
    bool battery_override_active_ = false;
    bool battery_render_pending_ = false;
    bool force_next_effect_render_ = false;
    bool battery_flash_ = false;
    uint8_t battery_percentage_ = 0;
    uint32_t battery_override_started_at_ = 0;
    uint32_t battery_override_duration_ms_ = 0;

    bool batteryOverrideActive(uint8_t *percentage = nullptr, bool *render_pending = nullptr, bool *flash = nullptr);
    void renderBatteryLevel(uint8_t percentage, bool visible = true);
    void renderEffectSnake();
    void renderEffectStaticColor();
    void renderEffectLightHouse();
    void renderTrailEffect();
    void renderFadeInEffect();
    void renderFadeOutEffect();

    void renderToBrightness();
    void ledsOff();

    unsigned long last_updated_ms;
};

#else

class LedRingTask
{
};

#endif
