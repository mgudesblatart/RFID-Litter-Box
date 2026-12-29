#pragma once
#include <cstdint>

namespace Config
{
    constexpr const char *FIRMWARE_VERSION = "0.1.0";

    // Serial & UART
    constexpr uint32_t SERIAL_BAUD_RATE = 115200;
    constexpr uint32_t RFID_BAUD_RATE = 9600;

    // Proximity Wake & IR Sensing
    constexpr uint32_t POLL_INTERVAL_MS = 250;
    constexpr uint32_t IR_PULSE_US = 100;
    constexpr uint8_t IR_SAMPLE_AVG_COUNT = 2;
    constexpr uint16_t DEFAULT_IR_THRESHOLD = 150;
    constexpr uint8_t DEFAULT_IR_CONFIRM_SAMPLES = 1;

    // Power Sequencing & RFID Timing
    constexpr uint32_t BOOST_SETTLE_MS = 50;
    constexpr uint32_t RFID_STARTUP_MS = 120;
    constexpr uint32_t RFID_SCAN_WINDOW_MS = 1800;

    // Servo Actuation & Latch Angles
    constexpr uint32_t SERVO_POWER_SETTLE_MS = 20;
    constexpr uint32_t SERVO_MOVE_MS = 450;
    constexpr uint16_t DEFAULT_LOCK_ANGLE = 0;
    constexpr uint16_t DEFAULT_UNLOCK_ANGLE = 90;
    constexpr uint16_t SERVO_MIN_ANGLE = 0;
    constexpr uint16_t SERVO_MAX_ANGLE = 180;

    // Unlock & Cooldown Timing
    constexpr uint32_t DEFAULT_UNLOCK_GRACE_MS = 6000;
    constexpr uint32_t DEFAULT_UNLOCK_MAX_MS = 25000;
    constexpr uint32_t DENIED_COOLDOWN_MS = 3000;
    constexpr uint32_t DENIED_MAX_WAIT_MS = 10000;

    // Button Timing
    constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
    constexpr uint32_t BTN_LEARN_HOLD_MS = 1000;
    constexpr uint32_t BTN_WIPE_HOLD_MS = 5000;
    constexpr uint32_t BTN_OVERRIDE_LONG_PRESS_MS = 1000;

    // Learn Mode & Bench CLI Timeouts
    constexpr uint32_t LEARN_TIMEOUT_MS = 15000;
    constexpr uint32_t BENCH_DIAG_IDLE_TIMEOUT_MS = 300000; // 5 minutes

    // Tag Storage & EM4100/EM4200 Frame Contract
    constexpr uint8_t MAX_AUTHORIZED_TAGS = 8;
    constexpr uint8_t RFID_TAG_HEX_LEN = 10;
    constexpr uint8_t RFID_FRAME_LEN = 14;
    constexpr uint8_t RFID_STX = 0x02;
    constexpr uint8_t RFID_ETX = 0x03;

    // NVS Persistence
    constexpr const char *NVS_NAMESPACE = "rfid_box";
    constexpr uint8_t NVS_SCHEMA_VERSION = 1;
} // namespace Config
