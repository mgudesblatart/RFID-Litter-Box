#include <unity.h>
#include "test_helpers.h"
#include "config/Config.h"
#include "config/Pins.h"
#include "controllers/PowerController.h"

void test_PowerController_begin_sets_all_rails_and_outputs_safe_off(void)
{
    PowerController power;
    power.begin();

    TEST_ASSERT_FALSE(power.isBoostEnabled());
    TEST_ASSERT_FALSE(power.isServoEnabled());
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::BOOST_RFID_EN));
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_EN));
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_PWM));
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::IR_LED_DRV));
    TEST_ASSERT_EQUAL_INT(Pins::STATUS_LED_OFF, MockHardware::getPinValue(Pins::STATUS_LED));
}

void test_PowerController_servo_rail_refuses_without_boost_when_auto_disabled(void)
{
    PowerController power;
    power.begin();

    TEST_ASSERT_FALSE(power.enableServoRail(/*autoEnableBoost=*/false, /*waitForSettle=*/false));
    TEST_ASSERT_FALSE(power.isServoEnabled());
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_EN));
}

void test_PowerController_servo_rail_auto_enables_boost_first_in_strict_order(void)
{
    PowerController power;
    power.begin();
    MockHardware::clearEvents();

    TEST_ASSERT_TRUE(power.enableServoRail(/*autoEnableBoost=*/true, /*waitForSettle=*/true));
    TEST_ASSERT_TRUE(power.isBoostEnabled());
    TEST_ASSERT_TRUE(power.isServoEnabled());

    int boostOnIdx = -1;
    int servoOnIdx = -1;
    const auto &events = MockHardware::getEvents();
    for (size_t i = 0; i < events.size(); ++i)
    {
        if (events[i].type == MockHardware::EventType::DIGITAL_WRITE &&
            events[i].pin == Pins::BOOST_RFID_EN && events[i].value == HIGH && boostOnIdx < 0)
        {
            boostOnIdx = static_cast<int>(i);
        }
        if (events[i].type == MockHardware::EventType::DIGITAL_WRITE &&
            events[i].pin == Pins::SERVO_EN && events[i].value == HIGH && servoOnIdx < 0)
        {
            servoOnIdx = static_cast<int>(i);
        }
    }

    TEST_ASSERT_TRUE(boostOnIdx >= 0);
    TEST_ASSERT_TRUE(servoOnIdx > boostOnIdx);
    TEST_ASSERT_EQUAL_UINT32(Config::BOOST_SETTLE_MS + Config::SERVO_POWER_SETTLE_MS, millis());
}

void test_PowerController_disable_boost_cuts_servo_and_pwm_first(void)
{
    PowerController power;
    power.begin();
    power.enableServoRail(true, false);
    digitalWrite(Pins::SERVO_PWM, HIGH);
    MockHardware::clearEvents();

    power.disableBoostRail();

    TEST_ASSERT_FALSE(power.isServoEnabled());
    TEST_ASSERT_FALSE(power.isBoostEnabled());

    int pwmLowIdx = -1;
    int servoOffIdx = -1;
    int boostOffIdx = -1;
    const auto &events = MockHardware::getEvents();
    for (size_t i = 0; i < events.size(); ++i)
    {
        if (events[i].type == MockHardware::EventType::DIGITAL_WRITE)
        {
            if (events[i].pin == Pins::SERVO_PWM && events[i].value == LOW && pwmLowIdx < 0)
            {
                pwmLowIdx = static_cast<int>(i);
            }
            if (events[i].pin == Pins::SERVO_EN && events[i].value == LOW && servoOffIdx < 0)
            {
                servoOffIdx = static_cast<int>(i);
            }
            if (events[i].pin == Pins::BOOST_RFID_EN && events[i].value == LOW && boostOffIdx < 0)
            {
                boostOffIdx = static_cast<int>(i);
            }
        }
    }

    TEST_ASSERT_TRUE(pwmLowIdx >= 0);
    TEST_ASSERT_TRUE(servoOffIdx > pwmLowIdx);
    TEST_ASSERT_TRUE(boostOffIdx > servoOffIdx);
}

void test_PowerController_sleep_cuts_all_rails_and_configures_wakeups(void)
{
    PowerController power;
    power.begin();
    power.enableServoRail(true, false);
    digitalWrite(Pins::STATUS_LED, Pins::STATUS_LED_ON);

    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_GPIO;
    PowerController::WakeCause cause = power.enterLightSleep(250, true, true);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(PowerController::WakeCause::BUTTON), static_cast<int>(cause));
    TEST_ASSERT_FALSE(power.isBoostEnabled());
    TEST_ASSERT_FALSE(power.isServoEnabled());
    TEST_ASSERT_EQUAL_INT(Pins::STATUS_LED_OFF, MockHardware::getPinValue(Pins::STATUS_LED));
    TEST_ASSERT_EQUAL_UINT64(250000ULL, MockSleep::state().timerWakeupUs);
    TEST_ASSERT_TRUE(MockSleep::state().gpioWakeupEnabled);
    TEST_ASSERT_EQUAL_INT(1, MockSleep::state().lightSleepCount);

    power.enterDeepSleep(0, true);
    TEST_ASSERT_EQUAL_INT(1, MockSleep::state().deepSleepCount);
    TEST_ASSERT_EQUAL_UINT64((1ULL << Pins::BTN_OVERRIDE), MockSleep::state().deepSleepGpioMask);
    TEST_ASSERT_EQUAL_INT(ESP_GPIO_WAKEUP_GPIO_LOW, MockSleep::state().deepSleepGpioMode);
}
