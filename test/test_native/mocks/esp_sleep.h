#pragma once
#include "Arduino.h"
#include <cstdint>

typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif

typedef int gpio_num_t;

typedef enum
{
    GPIO_INTR_DISABLE = 0,
    GPIO_INTR_LOW_LEVEL = 4,
    GPIO_INTR_HIGH_LEVEL = 5
} gpio_int_type_t;

typedef enum
{
    ESP_SLEEP_WAKEUP_UNDEFINED = 0,
    ESP_SLEEP_WAKEUP_TIMER = 4,
    ESP_SLEEP_WAKEUP_GPIO = 7
} esp_sleep_wakeup_cause_t;

typedef enum
{
    ESP_GPIO_WAKEUP_GPIO_LOW = 0,
    ESP_GPIO_WAKEUP_GPIO_HIGH = 1
} esp_deepsleep_gpio_wake_up_mode_t;

namespace MockSleep
{
    struct State
    {
        uint64_t timerWakeupUs = 0;
        bool gpioWakeupEnabled = false;
        uint64_t deepSleepGpioMask = 0;
        esp_deepsleep_gpio_wake_up_mode_t deepSleepGpioMode = ESP_GPIO_WAKEUP_GPIO_LOW;
        int lightSleepCount = 0;
        int deepSleepCount = 0;
        esp_sleep_wakeup_cause_t nextWakeupCause = ESP_SLEEP_WAKEUP_TIMER;
    };

    inline State &state()
    {
        static State s;
        return s;
    }

    inline void reset()
    {
        state() = State{};
    }
} // namespace MockSleep

inline esp_err_t esp_sleep_enable_timer_wakeup(uint64_t time_in_us)
{
    MockSleep::state().timerWakeupUs = time_in_us;
    return ESP_OK;
}

inline esp_err_t esp_sleep_enable_gpio_wakeup()
{
    MockSleep::state().gpioWakeupEnabled = true;
    return ESP_OK;
}

inline esp_err_t gpio_wakeup_enable(gpio_num_t gpio_num, gpio_int_type_t intr_type)
{
    (void)gpio_num;
    (void)intr_type;
    return ESP_OK;
}

inline esp_err_t esp_deep_sleep_enable_gpio_wakeup(uint64_t gpio_pin_mask, esp_deepsleep_gpio_wake_up_mode_t mode)
{
    MockSleep::state().deepSleepGpioMask = gpio_pin_mask;
    MockSleep::state().deepSleepGpioMode = mode;
    return ESP_OK;
}

inline esp_err_t esp_light_sleep_start()
{
    ++MockSleep::state().lightSleepCount;
    unsigned long sleepMs = static_cast<unsigned long>(MockSleep::state().timerWakeupUs / 1000ULL);
    MockHardware::recordEvent(MockHardware::EventType::LIGHT_SLEEP, -1, static_cast<int>(sleepMs));
    MockHardware::advanceMillis(sleepMs);
    return ESP_OK;
}

inline void esp_deep_sleep_start()
{
    ++MockSleep::state().deepSleepCount;
    unsigned long sleepMs = static_cast<unsigned long>(MockSleep::state().timerWakeupUs / 1000ULL);
    MockHardware::recordEvent(MockHardware::EventType::DEEP_SLEEP, -1, static_cast<int>(sleepMs));
}

inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause()
{
    return MockSleep::state().nextWakeupCause;
}
