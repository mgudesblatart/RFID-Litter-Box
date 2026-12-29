#include "PowerController.h"
#include "config/Config.h"
#include "config/Pins.h"
#include <esp_sleep.h>
#ifndef UNIT_TEST_NATIVE
#include <driver/gpio.h>
#endif

void PowerController::begin()
{
    pinMode(Pins::SERVO_PWM, OUTPUT);
    digitalWrite(Pins::SERVO_PWM, LOW);

    pinMode(Pins::SERVO_EN, OUTPUT);
    digitalWrite(Pins::SERVO_EN, Pins::POWER_RAIL_OFF);
    servoEnabled_ = false;

    pinMode(Pins::BOOST_RFID_EN, OUTPUT);
    digitalWrite(Pins::BOOST_RFID_EN, Pins::POWER_RAIL_OFF);
    boostEnabled_ = false;

    pinMode(Pins::IR_LED_DRV, OUTPUT);
    digitalWrite(Pins::IR_LED_DRV, LOW);

    pinMode(Pins::STATUS_LED, OUTPUT);
    digitalWrite(Pins::STATUS_LED, Pins::STATUS_LED_OFF);
}

void PowerController::enableBoostRail(bool waitForSettle)
{
    if (!boostEnabled_)
    {
        digitalWrite(Pins::BOOST_RFID_EN, Pins::POWER_RAIL_ON);
        boostEnabled_ = true;
        if (waitForSettle)
        {
            delay(Config::BOOST_SETTLE_MS);
        }
    }
}

void PowerController::disableBoostRail()
{
    // Safety invariant: always cut Stage 2 (and keep SERVO_PWM LOW) before cutting Stage 1
    if (servoEnabled_)
    {
        disableServoRail();
    }
    digitalWrite(Pins::BOOST_RFID_EN, Pins::POWER_RAIL_OFF);
    boostEnabled_ = false;
}

bool PowerController::enableServoRail(bool autoEnableBoost, bool waitForSettle)
{
    if (!boostEnabled_)
    {
        if (!autoEnableBoost)
        {
            return false;
        }
        enableBoostRail(waitForSettle);
    }

    if (!servoEnabled_)
    {
        digitalWrite(Pins::SERVO_EN, Pins::POWER_RAIL_ON);
        servoEnabled_ = true;
        if (waitForSettle)
        {
            delay(Config::SERVO_POWER_SETTLE_MS);
        }
    }
    return true;
}

void PowerController::disableServoRail()
{
    // Anti-backfeed invariant: drive SERVO_PWM LOW before cutting servo 5V power
    pinMode(Pins::SERVO_PWM, OUTPUT);
    digitalWrite(Pins::SERVO_PWM, LOW);
    digitalWrite(Pins::SERVO_EN, Pins::POWER_RAIL_OFF);
    servoEnabled_ = false;
}

void PowerController::cutAllPower()
{
    disableServoRail();
    disableBoostRail();
    digitalWrite(Pins::IR_LED_DRV, LOW);
    digitalWrite(Pins::STATUS_LED, Pins::STATUS_LED_OFF);
}

PowerController::WakeCause PowerController::enterLightSleep(uint32_t durationMs,
                                                            bool enableLearnWake,
                                                            bool enableOverrideWake)
{
    cutAllPower();

#ifdef DISABLE_SLEEP_FOR_BENCH
    (void)enableLearnWake;
    (void)enableOverrideWake;
    delay(durationMs);
    return WakeCause::TIMER;
#else
    if (durationMs > 0)
    {
        esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(durationMs) * 1000ULL);
    }

    if (enableLearnWake || enableOverrideWake)
    {
        if (enableLearnWake)
        {
            gpio_wakeup_enable(static_cast<gpio_num_t>(Pins::BTN_LEARN), GPIO_INTR_LOW_LEVEL);
        }
        if (enableOverrideWake)
        {
            gpio_wakeup_enable(static_cast<gpio_num_t>(Pins::BTN_OVERRIDE), GPIO_INTR_LOW_LEVEL);
        }
        esp_sleep_enable_gpio_wakeup();
    }

    esp_light_sleep_start();

    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    if (cause == ESP_SLEEP_WAKEUP_GPIO)
    {
        return WakeCause::BUTTON;
    }
    if (cause == ESP_SLEEP_WAKEUP_TIMER)
    {
        return WakeCause::TIMER;
    }
    return WakeCause::OTHER;
#endif
}

void PowerController::enterDeepSleep(uint32_t durationMs, bool enableOverrideWake)
{
    cutAllPower();

    if (durationMs > 0)
    {
        esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(durationMs) * 1000ULL);
    }

    if (enableOverrideWake)
    {
        uint64_t mask = (1ULL << Pins::BTN_OVERRIDE);
        esp_deep_sleep_enable_gpio_wakeup(mask, ESP_GPIO_WAKEUP_GPIO_LOW);
    }

    esp_deep_sleep_start();
}
