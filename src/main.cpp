#include <Arduino.h>
#include "config/Config.h"
#include "config/Pins.h"
#include "utilities/Logger.h"

namespace
{
    void initializeSafePinStates()
    {
        // Enforce Rev 2.1 electrical safety immediately on boot:
        // keep power rails OFF, servo PWM LOW, IR LED LOW, and active-LOW LED OFF.
        pinMode(Pins::SERVO_PWM, OUTPUT);
        digitalWrite(Pins::SERVO_PWM, LOW);

        pinMode(Pins::SERVO_EN, OUTPUT);
        digitalWrite(Pins::SERVO_EN, Pins::POWER_RAIL_OFF);

        pinMode(Pins::BOOST_RFID_EN, OUTPUT);
        digitalWrite(Pins::BOOST_RFID_EN, Pins::POWER_RAIL_OFF);

        pinMode(Pins::IR_LED_DRV, OUTPUT);
        digitalWrite(Pins::IR_LED_DRV, LOW);

        pinMode(Pins::STATUS_LED, OUTPUT);
        digitalWrite(Pins::STATUS_LED, Pins::STATUS_LED_OFF);

        pinMode(Pins::BTN_LEARN, INPUT);
        pinMode(Pins::BTN_OVERRIDE, INPUT);
        pinMode(Pins::IR_ADC, INPUT);
    }
} // namespace

void setup()
{
    initializeSafePinStates();

    Serial.begin(Config::SERIAL_BAUD_RATE);
    delay(200);

    Logger::logf(Logger::Level::INFO, "BOOT", "RFID Cat Litter Box Controller v%s", Config::FIRMWARE_VERSION);
    Logger::info("BOOT", "Safe pin defaults initialized (Phase 1 scaffold).");
}

void loop()
{
    delay(100);
}
