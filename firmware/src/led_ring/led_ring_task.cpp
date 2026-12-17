#if SK_LEDS

#include <FastLED.h>

CRGB leds[NUM_LEDS];
uint8_t ledsBrightness[NUM_LEDS];

uint8_t FULL_BRIGHTNESS = 127;

#include "led_ring_task.h"

// LED-ring animation and synchronization task implementation.
#include "../semaphore_guard.h"
#include "../util.h"

LedRingTask::LedRingTask(const uint8_t task_core) : Task{"Led_Ring", 1024 * 3, 0, task_core}
{

    render_effect_queue_ = xQueueCreate(10, sizeof(EffectSettings));

    mutex_ = xSemaphoreCreateMutex();

    assert(mutex_ != NULL);
}

LedRingTask::~LedRingTask()
{
    vQueueDelete(render_effect_queue_);

    vSemaphoreDelete(mutex_);
}

void LedRingTask::renderEffectSnake()
{
    const uint32_t frame_ms = 1000;

    if (millis() - effect_statuses[0].last_updated_ms > frame_ms)
    {
        uint8_t active_led_id = (effect_statuses[0].percent * NUM_LEDS) / 100;

        for (uint8_t i = 0; i < NUM_LEDS; i++)
        {

            if (i == active_led_id)
            {
                leds[i].setRGB(255, 0, 0);
            }
            else
            {
                leds[i].setRGB(10, 0, 0);
            }
        }
        effect_statuses[0].percent++;
        if (effect_statuses[0].percent > 100)
        {
            effect_statuses[0].percent = 0;
        }
        effect_statuses[0].last_updated_ms = millis();
        FastLED.show();
    }
}

void LedRingTask::renderTrailEffect()
{
    static uint8_t hue = 0; // Static variable to keep track of the hue
    FastLED.setBrightness(255);
    FastLED.clear();
    while (1)
    {
        if (batteryOverrideActive())
        {
            return;
        }

        for (int i = 0; i < NUM_LEDS; i++)
        {
            // Set the current LED to full color with changing hue
            leds[i] = CHSV(hue, 255, 255); // Use CHSV for hue cycling

            // Create the trail effect with dimming colors
            for (int j = 1; j < NUM_LEDS; j++)
            { // Adjusted to potentially cover the whole ring
                int value = 255;
                // Adjust the dimming calculation to accommodate circular logic
                for (int k = 1; k < j; k++)
                {
                    value = floor(value / 30 * 29); // Dimming the brightness for the trail effect
                }
                if (value < 0)
                    value = 0;

                // Calculate the index for the circular array
                int index = (i - j + NUM_LEDS) % NUM_LEDS;

                // Set the color of the trail LEDs with circular wrapping
                leds[index] = CHSV(hue, 255, value);
            }

            FastLED.show();
        }
        hue += 10; // Increment hue after completing the cycle for all LEDs
    }
}

void LedRingTask::renderEffectLightHouse()
{
    CRGB targetColor = CRGB(effect_settings.effect_main_color);
    CRGB accentColor = CRGB(effect_settings.effect_accent_color);
    uint8_t maxABright = accentColor.getLuma();

    bool exitCriteriaMet = false;    // This becomes true when all the LEDs are at minimum brightness.
    while (exitCriteriaMet == false) // Decrease brightness until it reaches zero level
    {
        if (batteryOverrideActive())
        {
            return;
        }

        exitCriteriaMet = true;
        if (millis() - last_updated_ms > 10)
        {
            // Scale RGB values by current brightness level to achieve the fade-out effect
            for (uint8_t i = 0; i < NUM_LEDS; i++)
            {
                if (i == 0)
                {

                    if (ledsBrightness[0] < effect_settings.effect_brightness)
                    {
                        ledsBrightness[0]++;
                        exitCriteriaMet = false;
                    }
                    else if (ledsBrightness[0] > effect_settings.effect_brightness)
                    {
                        ledsBrightness[0]--;
                        exitCriteriaMet = false;
                    }
                    leds[0] = blend(accentColor, targetColor, ledsBrightness[0]);
                }
                else
                {

                    // Decrease the color brightness of each LED in the array towards 0
                    if (ledsBrightness[i] > 0)
                    {
                        exitCriteriaMet = false;
                        ledsBrightness[i]--;
                    }
                    else if (ledsBrightness[i] < 0)
                    {
                        exitCriteriaMet = false;
                        ledsBrightness[i]++;
                    }
                }

                // Dim accent leds to zero brightness
                if (i != 0)
                {
                    uint8_t scaledBright = scale8(ledsBrightness[i], maxABright);

                    leds[i].r = scale8(accentColor.r, scaledBright);
                    leds[i].g = scale8(accentColor.g, scaledBright);
                    leds[i].b = scale8(accentColor.b, scaledBright);
                }
            }

            FastLED.show();
        }

        // The loop continues until all LEDs have been dimmed to zero brightness
    }
}

void LedRingTask::renderEffectStaticColor()
{
    const uint32_t frame_ms = 1000;

    if (millis() - effect_statuses[1].last_updated_ms > frame_ms)
    {
        // uint8_t active_led_id = (effect_statuses[0].percent * NUM_LEDS) / 100;

        for (uint8_t i = 0; i < NUM_LEDS; i++)
        {
            leds[i].setColorCode(effect_settings.effect_main_color);
            ledsBrightness[i] = FULL_BRIGHTNESS;
        }

        effect_statuses[1].last_updated_ms = millis();
        FastLED.show();
    }
}

void LedRingTask::renderFadeInEffect()
{
    uint32_t colorCode = effect_settings.effect_main_color; // Use the existing color code
    // Extract RGB components from colorCode
    uint8_t r = (colorCode >> 16) & 0xFF;
    uint8_t g = (colorCode >> 8) & 0xFF;
    uint8_t b = colorCode & 0xFF;

    bool exitCriteriaMet = false;    // this is true when all the leds are at full brightness.
    while (exitCriteriaMet == false) // Increase brightness until it reaches full level
    {
        if (batteryOverrideActive())
        {
            return;
        }

        exitCriteriaMet = true;
        // Scale RGB values by current brightness level to achieve the fade-in effect
        for (uint8_t i = 0; i < NUM_LEDS; i++)
        {
            // Set the color of each LED in the array with the current brightness level
            if (ledsBrightness[i] < effect_settings.effect_brightness)
            {
                exitCriteriaMet = false;
                ledsBrightness[i]++;
            }
            leds[i].setColorCode(effect_settings.effect_main_color);
        }

        // Show the LEDs with the updated brightness level
        FastLED.setBrightness(ledsBrightness[0]);
        FastLED.show();
    }
}

void LedRingTask::renderFadeOutEffect()
{
    uint32_t colorCode = effect_settings.effect_main_color; // Use the existing color code
    // Extract RGB components from colorCode
    uint8_t r = (colorCode >> 16) & 0xFF;
    uint8_t g = (colorCode >> 8) & 0xFF;
    uint8_t b = colorCode & 0xFF;

    bool exitCriteriaMet = false;    // This becomes true when all the LEDs are at minimum brightness.
    while (exitCriteriaMet == false) // Decrease brightness until it reaches zero level
    {
        if (batteryOverrideActive())
        {
            return;
        }

        exitCriteriaMet = true;
        // Scale RGB values by current brightness level to achieve the fade-out effect
        for (uint8_t i = 0; i < NUM_LEDS; i++)
        {
            // Decrease the color brightness of each LED in the array towards zero
            if (ledsBrightness[i] > effect_settings.effect_brightness)
            {
                exitCriteriaMet = false;
                ledsBrightness[i]--;
                leds[i].setColorCode(effect_settings.effect_main_color);
            }
        }

        // Show the LEDs with the updated brightness level
        FastLED.setBrightness(ledsBrightness[0]);
        FastLED.show();
    }
}

void LedRingTask::renderToBrightness()
{
    CRGB targetColor = CRGB(effect_settings.effect_main_color);
    uint8_t maxCBrightness = targetColor.getLuma();

    bool exitCriteriaMet = false;    // This becomes true when all the LEDs are at minimum brightness.
    while (exitCriteriaMet == false) // Decrease brightness until it reaches zero level
    {
        if (batteryOverrideActive())
        {
            return;
        }

        if (millis() - last_updated_ms > 10)
        {
            exitCriteriaMet = true;
            // Scale RGB values by current brightness level to achieve the fade-out effect
            for (uint8_t i = 0; i < NUM_LEDS; i++)
            {
                // Decrease the color brightness of each LED in the array towards zero
                if (ledsBrightness[i] > effect_settings.effect_brightness)
                {
                    exitCriteriaMet = false;
                    ledsBrightness[i]--;
                }
                else if (ledsBrightness[i] < effect_settings.effect_brightness)
                {
                    exitCriteriaMet = false;
                    ledsBrightness[i]++;
                }

                CRGB currentColor = leds[i];
                if (currentColor != targetColor)
                {
                    currentColor = blend(currentColor, targetColor, ledsBrightness[i]);
                }

                uint8_t scaledBright = scale8(ledsBrightness[i], maxCBrightness);

                leds[i].r = scale8(targetColor.r, scaledBright);
                leds[i].g = scale8(targetColor.g, scaledBright);
                leds[i].b = scale8(targetColor.b, scaledBright);
            }

            FastLED.show();
        }
    }
}

void LedRingTask::ledsOff()
{
    FastLED.clear();
    FastLED.show();
}

void LedRingTask::run()
{

    FastLED.addLeds<WS2812B, PIN_LED_DATA, GRB>(leds, NUM_LEDS);
    uint8_t hue = 39;
    for (int i = 0; i < NUM_LEDS; i++)
    {
        // Set the current LED to full color with changing hue
        leds[i] = CHSV(hue, 255, 255); // Use CHSV for hue cycling

        // Create the trail effect with dimming colors
        for (int j = 1; j < NUM_LEDS; j++)
        { // Adjusted to potentially cover the whole ring
            int value = 255;
            // Adjust the dimming calculation to accommodate circular logic
            for (int k = 1; k < j; k++)
            {
                value = floor(value / 30 * 29); // Dimming the brightness for the trail effect
            }
            if (value < 0)
                value = 0;

            // Calculate the index for the circular array
            int index = (i - j + NUM_LEDS) % NUM_LEDS;

            // Set the color of the trail LEDs with circular wrapping
            leds[index] = CHSV(hue, 255, value);
        }

        FastLED.show();
    }
    FastLED.clear();
    FastLED.setBrightness(155);
    FastLED.show();

    unsigned long last_log_ms = millis();

    bool battery_display_was_active = false;
    uint32_t last_battery_flash_ms = 0;
    bool battery_flash_on = true;
    while (1)
    {
        uint8_t battery_percentage = 0;
        bool render_battery = false;
        bool battery_flash = false;
        if (batteryOverrideActive(&battery_percentage, &render_battery, &battery_flash))
        {
            if (render_battery)
            {
                renderBatteryLevel(battery_percentage);
                battery_flash_on = true;
                last_battery_flash_ms = millis();
            }
            else if (battery_flash && millis() - last_battery_flash_ms >= 250)
            {
                battery_flash_on = !battery_flash_on;
                last_battery_flash_ms = millis();
                renderBatteryLevel(battery_percentage, battery_flash_on);
            }
            battery_display_was_active = true;
            delay(1);
            continue;
        }
        if (battery_display_was_active)
        {
            force_next_effect_render_ = true;
            battery_display_was_active = false;
        }

        // Attempt to receive an item from the render_effect_queue_ without blocking.
        // - render_effect_queue_ is the queue handle from which we're trying to receive an item.
        // - &effect_settings is a pointer to the variable where the received item will be stored.
        // - 0 specifies that the call should not wait (block) if the queue is empty.
        // If an item is successfully received (return value is pdTRUE), the code within the if-statement executes.
        // This is useful for checking the queue and responding to events without delaying program execution.
        if (xQueueReceive(render_effect_queue_, &effect_settings, 0) == pdTRUE)
        {
            if (!force_next_effect_render_ && effect_settings.effect_type == old_effect_settings.effect_type) // PREVENTS LED FLICKERING (only render new effects)
            {
                if (effect_settings.effect_type == EffectType::TO_BRIGHTNESS && effect_settings.effect_brightness == old_effect_settings.effect_brightness)
                {
                    delay(10);
                    continue;
                }
            }

            force_next_effect_render_ = false;
            old_effect_settings = effect_settings;

            switch (effect_settings.effect_type)
            {
            case EffectType::SNAKE:
                // TODO: disabled for a Demo
                renderEffectSnake();
                break;
            case EffectType::STATIC_COLOR:
                renderEffectStaticColor();
                break;
            case EffectType::LIGHT_HOUSE:
                renderEffectLightHouse();
                break;
            case EffectType::TRAIL:
                renderTrailEffect();
                break;
            case EffectType::FADE_IN:
                renderFadeInEffect();
                break;
            case EffectType::FADE_OUT:
                renderFadeOutEffect();
                break;
            case EffectType::LEDS_OFF:
                ledsOff();
                LOGV(LOG_LEVEL_DEBUG, "LEDs Off");
            case EffectType::TO_BRIGHTNESS:
                renderToBrightness();
                break;
            default:
                break;
            }

            if (millis() - last_log_ms > 1000)
            {
                last_log_ms = millis();
                LOGV(LOG_LEVEL_DEBUG, "Effect Type: %d", effect_settings.effect_type);
            }
        }

        delay(1);
    }
}

void LedRingTask::setEffect(EffectSettings effect_settings)
{
    SemaphoreGuard lock(mutex_);
    if (battery_override_active_ &&
        millis() - battery_override_started_at_ < battery_override_duration_ms_)
    {
        return;
    }

    xQueueSend(render_effect_queue_, &effect_settings, 0); // portMAX_DELAY
}

void LedRingTask::showBatteryLevel(uint8_t percentage, uint32_t duration_ms, bool flash)
{
    SemaphoreGuard lock(mutex_);
    battery_percentage_ = percentage > 100 ? 100 : percentage;
    battery_flash_ = flash;
    battery_override_started_at_ = millis();
    battery_override_duration_ms_ = duration_ms;
    battery_override_active_ = true;
    battery_render_pending_ = true;
    xQueueReset(render_effect_queue_);
}

bool LedRingTask::batteryOverrideActive(
    uint8_t *percentage, bool *render_pending, bool *flash)
{
    SemaphoreGuard lock(mutex_);
    if (!battery_override_active_)
    {
        return false;
    }

    if (millis() - battery_override_started_at_ >= battery_override_duration_ms_)
    {
        battery_override_active_ = false;
        battery_render_pending_ = false;
        return false;
    }

    if (percentage != nullptr)
    {
        *percentage = battery_percentage_;
    }
    if (render_pending != nullptr)
    {
        *render_pending = battery_render_pending_;
        battery_render_pending_ = false;
    }
    if (flash != nullptr)
    {
        *flash = battery_flash_;
    }
    return true;
}

void LedRingTask::renderBatteryLevel(uint8_t percentage, bool visible)
{
    const uint8_t lit_led_count = (percentage * NUM_LEDS) / 100;
    const uint8_t hue = (percentage * 96) / 100;
    const CRGB battery_color = CHSV(hue, 255, 255);

    for (uint8_t i = 0; i < NUM_LEDS; i++)
    {
        const bool led_is_lit = visible && i < lit_led_count;
        leds[i] = led_is_lit ? battery_color : CRGB::Black;
        ledsBrightness[i] = led_is_lit ? FULL_BRIGHTNESS : 0;
    }
    FastLED.show();
}

#endif