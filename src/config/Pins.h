#pragma once
#include <Arduino.h>

// ============================================================================
// Rev 2.1 Hardware Pinout Contract — ESP32-C3 SuperMini / 0.42" OLED Drop-In
// Authoritative schematic:
//   docs/rfid_cat_litter_box_controller_rev_2_5v_boost_n_p_high_side_drivers.html
// ============================================================================

namespace Pins
{
    // Proximity IR Sensor Pair (940 nm, overhead tunnel threshold)
    constexpr int IR_ADC = 0;      // ADC1_CH0, R2 (10k) pull-up to 3.3V, reflected IR pulls LOW
    constexpr int IR_LED_DRV = 21; // Via R1 (100R) to Clear IR LED anode (~20 mA pulsed 100 us)

    // SG90 Servo Latch (Switched +5.0V via Stage 2)
    constexpr int SERVO_PWM = 1; // Via R11 (1k) anti-backfeed; detach + drive LOW before SERVO_EN OFF

    // User Inputs (RTC deep-sleep wake capable: GPIO 0-5, external 10k pull-ups R7/R8)
    constexpr int BTN_LEARN = 3;    // Active-LOW, hold >= 1s to learn, >= 5s to wipe tags
    constexpr int BTN_OVERRIDE = 4; // Active-LOW, short press toggle manual Lock/Unlock, >= 1s exit

    // Reserved I2C for Optional 0.42" OLED Debug Display (72x40 SSD1306)
    constexpr int OLED_SDA = 5;
    constexpr int OLED_SCL = 6;

    // Dual High-Side N/P MOSFET Power Gates (AO3400 + SI2301, HIGH = ON)
    constexpr int BOOST_RFID_EN = 7; // Stage 1: Switches VBAT upstream of 5V Boost + Grove RFID
    constexpr int SERVO_EN = 10;     // Stage 2: Switches +5.0V (from Boost) to SG90 servo

    // External Green Status LED (Rev 2.1)
    // Wired Active-LOW: +3.3V -> R12 (330-470R) -> LED1 (A->K) -> GPIO 8
    // Strapping-safe for SPI & Download boot; draws 0 uA when HIGH or high-Z in sleep.
    // Alternative: GPIO 2 active-LOW + 10k pull-up to +3.3V.
    constexpr int STATUS_LED = 8;
    constexpr bool STATUS_LED_ACTIVE_LOW = true;

    // Seeed Studio Grove 125 kHz RFID Reader (UART 9600 8N1 via R9 2.2k / R10 3.3k divider)
    // Bound to HardwareSerial(1) with TX = -1 so UART never interferes with GPIO 21 (IR_LED_DRV).
    constexpr int RFID_RX = 20;
    constexpr int RFID_TX = -1;

    // Logic Polarity Constants
    constexpr int POWER_RAIL_ON = HIGH;
    constexpr int POWER_RAIL_OFF = LOW;
    constexpr int BUTTON_PRESSED = LOW;
    constexpr int STATUS_LED_ON = STATUS_LED_ACTIVE_LOW ? LOW : HIGH;
    constexpr int STATUS_LED_OFF = STATUS_LED_ACTIVE_LOW ? HIGH : LOW;
} // namespace Pins
