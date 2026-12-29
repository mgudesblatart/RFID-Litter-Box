#include <unity.h>
#include "test_helpers.h"
#include "config/Pins.h"
#include "controllers/StatusLedController.h"

void test_StatusLed_active_low_polarity_and_oneshot_completion(void)
{
    StatusLedController led;
    led.begin();

    TEST_ASSERT_FALSE(led.isBusy());
    TEST_ASSERT_FALSE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(HIGH, MockHardware::getPinValue(Pins::STATUS_LED));

    // UNLOCK_OK = 100ms ON, 100ms OFF, 100ms ON -> OFF
    led.play(StatusLedController::Pattern::UNLOCK_OK, 1000);
    TEST_ASSERT_TRUE(led.isBusy());
    TEST_ASSERT_TRUE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::STATUS_LED));

    led.update(1100);
    TEST_ASSERT_TRUE(led.isBusy());
    TEST_ASSERT_FALSE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(HIGH, MockHardware::getPinValue(Pins::STATUS_LED));

    led.update(1200);
    TEST_ASSERT_TRUE(led.isBusy());
    TEST_ASSERT_TRUE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::STATUS_LED));

    led.update(1300);
    TEST_ASSERT_FALSE(led.isBusy());
    TEST_ASSERT_FALSE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(HIGH, MockHardware::getPinValue(Pins::STATUS_LED));
}

void test_StatusLed_learn_wait_loops_until_stopped(void)
{
    StatusLedController led;
    led.begin();

    led.play(StatusLedController::Pattern::LEARN_WAIT_LOOP, 0);
    TEST_ASSERT_TRUE(led.isLedOn());

    led.update(250);
    TEST_ASSERT_FALSE(led.isLedOn());
    TEST_ASSERT_TRUE(led.isBusy());

    led.update(500);
    TEST_ASSERT_TRUE(led.isLedOn());
    TEST_ASSERT_TRUE(led.isBusy());

    led.stop();
    TEST_ASSERT_FALSE(led.isBusy());
    TEST_ASSERT_FALSE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(HIGH, MockHardware::getPinValue(Pins::STATUS_LED));
}

void test_StatusLed_wipe_pattern_completes_cleanly_to_off(void)
{
    StatusLedController led;
    led.begin();

    led.play(StatusLedController::Pattern::WIPE_CONFIRMED, 500);
    TEST_ASSERT_TRUE(led.isBusy());

    // Advance well past total pattern length (5*100 + 4*100 + 150 + 800 = 1850 ms)
    led.update(2500);
    TEST_ASSERT_FALSE(led.isBusy());
    TEST_ASSERT_FALSE(led.isLedOn());
    TEST_ASSERT_EQUAL_INT(HIGH, MockHardware::getPinValue(Pins::STATUS_LED));
}
