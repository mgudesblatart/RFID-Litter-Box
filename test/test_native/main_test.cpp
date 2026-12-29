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

// Phase 2 PowerController Tests
extern void test_PowerController_begin_sets_all_rails_and_outputs_safe_off(void);
extern void test_PowerController_servo_rail_refuses_without_boost_when_auto_disabled(void);
extern void test_PowerController_servo_rail_auto_enables_boost_first_in_strict_order(void);
extern void test_PowerController_disable_boost_cuts_servo_and_pwm_first(void);
extern void test_PowerController_sleep_cuts_all_rails_and_configures_wakeups(void);

// Phase 2 IrSensorController Tests
extern void test_IrSensor_computes_delta_and_pulses_led_safely(void);
extern void test_IrSensor_rejects_high_ambient_sunlight_shift(void);
extern void test_IrSensor_clamps_negative_delta_to_zero(void);
extern void test_IrSensor_confirm_samples_requires_consecutive_triggers(void);

// Phase 2 RfidController Tests
extern void test_Rfid_parses_valid_em4100_frame_and_normalizes_uppercase(void);
extern void test_Rfid_rejects_bad_checksum_and_sets_checksum_error(void);
extern void test_Rfid_recovers_from_garbage_prefix_and_nested_stx(void);
extern void test_Rfid_rejects_non_hex_and_bad_etx(void);
extern void test_Rfid_flush_clears_stale_uart_bytes(void);

// Phase 2 LatchServoController Tests
extern void test_LatchServo_unlock_enforces_exact_power_and_anti_backfeed_sequence(void);
extern void test_LatchServo_keep_boost_on_preserves_stage1_rail(void);
extern void test_LatchServo_clamps_out_of_range_angles(void);

// Phase 2 ButtonController Tests
extern void test_Button_rejects_short_bounce_glitches(void);
extern void test_Button_learn_short_tap_vs_learn_hold_vs_wipe_hold(void);
extern void test_Button_override_short_press_vs_long_press(void);

// Phase 2 StatusLedController Tests
extern void test_StatusLed_active_low_polarity_and_oneshot_completion(void);
extern void test_StatusLed_learn_wait_loops_until_stopped(void);
extern void test_StatusLed_wipe_pattern_completes_cleanly_to_off(void);

// Phase 2 TagStorage Tests
extern void test_TagStorage_enrolls_deduplicates_caps_at_8_and_persists(void);
extern void test_TagStorage_remove_and_wipe_preserve_calibration(void);
extern void test_TagStorage_calibration_clamps_persists_and_resets(void);

// Phase 3 OledDisplay Tests
extern void test_OledDisplay_initializes_verified_pins_and_renders_4_lines(void);

// Phase 3 SerialCli Tests
extern void test_SerialCli_help_status_and_exit_actions(void);
extern void test_SerialCli_ir_sample_and_streaming(void);
extern void test_SerialCli_power_enforces_stage1_before_stage2(void);
extern void test_SerialCli_servo_and_config_persist_to_nvs(void);
extern void test_SerialCli_tags_and_rfid_scan_commands(void);
extern void test_SerialCli_sleep_commands_cut_rails_and_invoke_sleep(void);

// Phase 3 MainController End-to-End FSM Tests
extern void test_MainController_cold_boot_locks_latch_and_enters_sleep_poll(void);
extern void test_MainController_authorized_tag_unlocks_extends_on_ir_and_relocks_at_max_cap(void);
extern void test_MainController_unauthorized_tag_enters_denied_cooldown_until_ir_clears(void);
extern void test_MainController_learn_mode_enrolls_new_tag_and_short_tap_cancels(void);
extern void test_MainController_wipe_hold_clears_tags_and_locks_latch(void);
extern void test_MainController_manual_override_toggles_sleeps_deep_and_long_press_exits(void);
extern void test_MainController_bench_diag_pauses_sleep_and_exits_cleanly(void);

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    UNITY_BEGIN();

    // Foundation
    RUN_TEST(test_Pins_rev21_contract_has_no_conflicts);
    RUN_TEST(test_Config_defaults_are_internally_consistent);
    RUN_TEST(test_Logger_filters_by_level_and_formats_output);
    RUN_TEST(test_MockHardware_records_gpio_and_servo_sequence);
    RUN_TEST(test_MockHardware_ir_adc_model_and_preferences_persist);

    // PowerController
    RUN_TEST(test_PowerController_begin_sets_all_rails_and_outputs_safe_off);
    RUN_TEST(test_PowerController_servo_rail_refuses_without_boost_when_auto_disabled);
    RUN_TEST(test_PowerController_servo_rail_auto_enables_boost_first_in_strict_order);
    RUN_TEST(test_PowerController_disable_boost_cuts_servo_and_pwm_first);
    RUN_TEST(test_PowerController_sleep_cuts_all_rails_and_configures_wakeups);

    // IrSensorController
    RUN_TEST(test_IrSensor_computes_delta_and_pulses_led_safely);
    RUN_TEST(test_IrSensor_rejects_high_ambient_sunlight_shift);
    RUN_TEST(test_IrSensor_clamps_negative_delta_to_zero);
    RUN_TEST(test_IrSensor_confirm_samples_requires_consecutive_triggers);

    // RfidController
    RUN_TEST(test_Rfid_parses_valid_em4100_frame_and_normalizes_uppercase);
    RUN_TEST(test_Rfid_rejects_bad_checksum_and_sets_checksum_error);
    RUN_TEST(test_Rfid_recovers_from_garbage_prefix_and_nested_stx);
    RUN_TEST(test_Rfid_rejects_non_hex_and_bad_etx);
    RUN_TEST(test_Rfid_flush_clears_stale_uart_bytes);

    // LatchServoController
    RUN_TEST(test_LatchServo_unlock_enforces_exact_power_and_anti_backfeed_sequence);
    RUN_TEST(test_LatchServo_keep_boost_on_preserves_stage1_rail);
    RUN_TEST(test_LatchServo_clamps_out_of_range_angles);

    // ButtonController
    RUN_TEST(test_Button_rejects_short_bounce_glitches);
    RUN_TEST(test_Button_learn_short_tap_vs_learn_hold_vs_wipe_hold);
    RUN_TEST(test_Button_override_short_press_vs_long_press);

    // StatusLedController
    RUN_TEST(test_StatusLed_active_low_polarity_and_oneshot_completion);
    RUN_TEST(test_StatusLed_learn_wait_loops_until_stopped);
    RUN_TEST(test_StatusLed_wipe_pattern_completes_cleanly_to_off);

    // TagStorage
    RUN_TEST(test_TagStorage_enrolls_deduplicates_caps_at_8_and_persists);
    RUN_TEST(test_TagStorage_remove_and_wipe_preserve_calibration);
    RUN_TEST(test_TagStorage_calibration_clamps_persists_and_resets);

    // OledDisplay
    RUN_TEST(test_OledDisplay_initializes_verified_pins_and_renders_4_lines);

    // SerialCli
    RUN_TEST(test_SerialCli_help_status_and_exit_actions);
    RUN_TEST(test_SerialCli_ir_sample_and_streaming);
    RUN_TEST(test_SerialCli_power_enforces_stage1_before_stage2);
    RUN_TEST(test_SerialCli_servo_and_config_persist_to_nvs);
    RUN_TEST(test_SerialCli_tags_and_rfid_scan_commands);
    RUN_TEST(test_SerialCli_sleep_commands_cut_rails_and_invoke_sleep);

    // MainController End-to-End FSM
    RUN_TEST(test_MainController_cold_boot_locks_latch_and_enters_sleep_poll);
    RUN_TEST(test_MainController_authorized_tag_unlocks_extends_on_ir_and_relocks_at_max_cap);
    RUN_TEST(test_MainController_unauthorized_tag_enters_denied_cooldown_until_ir_clears);
    RUN_TEST(test_MainController_learn_mode_enrolls_new_tag_and_short_tap_cancels);
    RUN_TEST(test_MainController_wipe_hold_clears_tags_and_locks_latch);
    RUN_TEST(test_MainController_manual_override_toggles_sleeps_deep_and_long_press_exits);
    RUN_TEST(test_MainController_bench_diag_pauses_sleep_and_exits_cleanly);

    return UNITY_END();
}
