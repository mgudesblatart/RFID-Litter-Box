#include <unity.h>
#include "test_helpers.h"
#include "config/Config.h"
#include "config/Pins.h"
#include "controllers/LatchServoController.h"
#include "controllers/PowerController.h"

void test_LatchServo_unlock_enforces_exact_power_and_anti_backfeed_sequence(void)
{
    PowerController power;
    power.begin();
    LatchServoController latch(power);
    latch.begin(10, 95);
    MockHardware::clearEvents();

    TEST_ASSERT_TRUE(latch.unlock(/*keepBoostOn=*/false));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::UNLOCKED),
                          static_cast<int>(latch.getPosition()));
    TEST_ASSERT_EQUAL_UINT16(95, latch.getLastAngle());
    TEST_ASSERT_FALSE(power.isServoEnabled());
    TEST_ASSERT_FALSE(power.isBoostEnabled());
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_PWM));

    int boostOn = -1;
    int servoOn = -1;
    int servoAttach = -1;
    int servoWrite = -1;
    int servoDetach = -1;
    int pwmLowAfterDetach = -1;
    int servoOff = -1;
    int boostOff = -1;

    const auto &events = MockHardware::getEvents();
    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto &e = events[i];
        if (e.type == MockHardware::EventType::DIGITAL_WRITE && e.pin == Pins::BOOST_RFID_EN && e.value == HIGH && boostOn < 0)
            boostOn = static_cast<int>(i);
        if (e.type == MockHardware::EventType::DIGITAL_WRITE && e.pin == Pins::SERVO_EN && e.value == HIGH && servoOn < 0)
            servoOn = static_cast<int>(i);
        if (e.type == MockHardware::EventType::SERVO_ATTACH && e.pin == Pins::SERVO_PWM && servoAttach < 0)
            servoAttach = static_cast<int>(i);
        if (e.type == MockHardware::EventType::SERVO_WRITE && e.pin == Pins::SERVO_PWM && e.value == 95 && servoWrite < 0)
            servoWrite = static_cast<int>(i);
        if (e.type == MockHardware::EventType::SERVO_DETACH && e.pin == Pins::SERVO_PWM && servoDetach < 0)
            servoDetach = static_cast<int>(i);
        if (servoDetach >= 0 && e.type == MockHardware::EventType::DIGITAL_WRITE &&
            e.pin == Pins::SERVO_PWM && e.value == LOW && pwmLowAfterDetach < 0)
            pwmLowAfterDetach = static_cast<int>(i);
        if (e.type == MockHardware::EventType::DIGITAL_WRITE && e.pin == Pins::SERVO_EN && e.value == LOW && servoOff < 0)
            servoOff = static_cast<int>(i);
        if (e.type == MockHardware::EventType::DIGITAL_WRITE && e.pin == Pins::BOOST_RFID_EN && e.value == LOW && boostOff < 0)
            boostOff = static_cast<int>(i);
    }

    TEST_ASSERT_TRUE(boostOn >= 0);
    TEST_ASSERT_TRUE(servoOn > boostOn);
    TEST_ASSERT_TRUE(servoAttach > servoOn);
    TEST_ASSERT_TRUE(servoWrite > servoAttach);
    TEST_ASSERT_TRUE(servoDetach > servoWrite);
    TEST_ASSERT_TRUE(pwmLowAfterDetach > servoDetach);
    TEST_ASSERT_TRUE(servoOff > pwmLowAfterDetach);
    TEST_ASSERT_TRUE(boostOff > servoOff);
}

void test_LatchServo_keep_boost_on_preserves_stage1_rail(void)
{
    PowerController power;
    power.begin();
    power.enableBoostRail(false);
    LatchServoController latch(power);
    latch.begin(0, 90);

    TEST_ASSERT_TRUE(latch.lock(/*keepBoostOn=*/true));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::LOCKED),
                          static_cast<int>(latch.getPosition()));
    TEST_ASSERT_FALSE(power.isServoEnabled());
    TEST_ASSERT_TRUE(power.isBoostEnabled());
}

void test_LatchServo_clamps_out_of_range_angles(void)
{
    PowerController power;
    power.begin();
    LatchServoController latch(power);
    latch.begin(5, 240);

    TEST_ASSERT_EQUAL_UINT16(5, latch.getLockAngle());
    TEST_ASSERT_EQUAL_UINT16(180, latch.getUnlockAngle());

    TEST_ASSERT_TRUE(latch.moveToAngle(300));
    TEST_ASSERT_EQUAL_UINT16(180, latch.getLastAngle());
}
