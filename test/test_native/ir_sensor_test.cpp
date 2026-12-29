#include <unity.h>
#include "test_helpers.h"
#include "config/Pins.h"
#include "controllers/IrSensorController.h"

void test_IrSensor_computes_delta_and_pulses_led_safely(void)
{
    IrSensorController ir;
    ir.begin();
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3900, 3400);

    IrSensorController::Sample s = ir.sample(200);
    TEST_ASSERT_EQUAL_INT(3900, s.ambient);
    TEST_ASSERT_EQUAL_INT(3400, s.pulsed);
    TEST_ASSERT_EQUAL_INT(500, s.delta);
    TEST_ASSERT_TRUE(s.triggered);
    // IR LED must always be returned LOW after measurement
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::IR_LED_DRV));
}

void test_IrSensor_rejects_high_ambient_sunlight_shift(void)
{
    IrSensorController ir;
    ir.begin();
    // Bright room lowers both ambient and pulsed equally -> tiny delta
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 1800, 1760);

    IrSensorController::Sample s = ir.sample(150);
    TEST_ASSERT_EQUAL_INT(40, s.delta);
    TEST_ASSERT_FALSE(s.triggered);
}

void test_IrSensor_clamps_negative_delta_to_zero(void)
{
    IrSensorController ir;
    ir.begin();
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3000, 3100);

    IrSensorController::Sample s = ir.sample(150);
    TEST_ASSERT_EQUAL_INT(0, s.delta);
    TEST_ASSERT_FALSE(s.triggered);
}

void test_IrSensor_confirm_samples_requires_consecutive_triggers(void)
{
    IrSensorController ir;
    ir.begin();
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3800, 3500);

    // Need 2 consecutive triggers
    TEST_ASSERT_FALSE(ir.checkPresence(150, 2));
    TEST_ASSERT_EQUAL_UINT8(1, ir.getConfirmCount());

    // Noise dip resets count
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3800, 3780);
    TEST_ASSERT_FALSE(ir.checkPresence(150, 2));
    TEST_ASSERT_EQUAL_UINT8(0, ir.getConfirmCount());

    // Two consecutive detections succeed
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3800, 3400);
    TEST_ASSERT_FALSE(ir.checkPresence(150, 2));
    TEST_ASSERT_TRUE(ir.checkPresence(150, 2));
}
