#include <unity.h>
#include "unity_config.h"
#include "test_helpers.h"

void setUp(void)
{
    resetAllMocks();
}

void tearDown(void)
{
}

// Phase 1 Foundation Tests
extern void test_Pins_rev21_contract_has_no_conflicts(void);
extern void test_Config_defaults_are_internally_consistent(void);
extern void test_Logger_filters_by_level_and_formats_output(void);
extern void test_MockHardware_records_gpio_and_servo_sequence(void);
extern void test_MockHardware_ir_adc_model_and_preferences_persist(void);

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    UNITY_BEGIN();

    RUN_TEST(test_Pins_rev21_contract_has_no_conflicts);
    RUN_TEST(test_Config_defaults_are_internally_consistent);
    RUN_TEST(test_Logger_filters_by_level_and_formats_output);
    RUN_TEST(test_MockHardware_records_gpio_and_servo_sequence);
    RUN_TEST(test_MockHardware_ir_adc_model_and_preferences_persist);

    return UNITY_END();
}
