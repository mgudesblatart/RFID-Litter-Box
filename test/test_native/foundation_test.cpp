#include <unity.h>
#include <set>
#include "test_helpers.h"
#include "config/Pins.h"
#include "config/Config.h"
#include "utilities/Logger.h"

void test_Pins_rev21_contract_has_no_conflicts(void)
{
    const int assignedPins[] = {
        Pins::IR_ADC,
        Pins::SERVO_PWM,
        Pins::BTN_LEARN,
        Pins::BTN_OVERRIDE,
        Pins::OLED_SDA,
        Pins::OLED_SCL,
        Pins::BOOST_RFID_EN,
        Pins::STATUS_LED,
        Pins::SERVO_EN,
        Pins::RFID_RX,
        Pins::IR_LED_DRV
    };

    std::set<int> uniquePins;
    for (int pin : assignedPins)
    {
        TEST_ASSERT_TRUE_MESSAGE(uniquePins.insert(pin).second, "Duplicate GPIO assignment detected");
    }

    // Verify exact Rev 2.1 GPIO assignments
    TEST_ASSERT_EQUAL_INT(0, Pins::IR_ADC);
    TEST_ASSERT_EQUAL_INT(1, Pins::SERVO_PWM);
    TEST_ASSERT_EQUAL_INT(3, Pins::BTN_LEARN);
    TEST_ASSERT_EQUAL_INT(4, Pins::BTN_OVERRIDE);
    TEST_ASSERT_EQUAL_INT(5, Pins::OLED_SDA);
    TEST_ASSERT_EQUAL_INT(6, Pins::OLED_SCL);
    TEST_ASSERT_EQUAL_INT(7, Pins::BOOST_RFID_EN);
    TEST_ASSERT_EQUAL_INT(8, Pins::STATUS_LED);
    TEST_ASSERT_EQUAL_INT(10, Pins::SERVO_EN);
    TEST_ASSERT_EQUAL_INT(20, Pins::RFID_RX);
    TEST_ASSERT_EQUAL_INT(-1, Pins::RFID_TX);
    TEST_ASSERT_EQUAL_INT(21, Pins::IR_LED_DRV);

    // RTC wake buttons must reside in ESP32-C3 RTC domain (GPIO 0..5)
    TEST_ASSERT_TRUE(Pins::BTN_LEARN >= 0 && Pins::BTN_LEARN <= 5);
    TEST_ASSERT_TRUE(Pins::BTN_OVERRIDE >= 0 && Pins::BTN_OVERRIDE <= 5);

    // Green Status LED is active-LOW for strapping safety & 0 uA sleep
    TEST_ASSERT_TRUE(Pins::STATUS_LED_ACTIVE_LOW);
    TEST_ASSERT_EQUAL_INT(LOW, Pins::STATUS_LED_ON);
    TEST_ASSERT_EQUAL_INT(HIGH, Pins::STATUS_LED_OFF);
}

void test_Config_defaults_are_internally_consistent(void)
{
    TEST_ASSERT_TRUE(Config::BTN_WIPE_HOLD_MS > Config::BTN_LEARN_HOLD_MS);
    TEST_ASSERT_TRUE(Config::DEFAULT_UNLOCK_MAX_MS >= Config::DEFAULT_UNLOCK_GRACE_MS);
    TEST_ASSERT_EQUAL_UINT8(8, Config::MAX_AUTHORIZED_TAGS);
    TEST_ASSERT_EQUAL_UINT8(14, Config::RFID_FRAME_LEN);
    TEST_ASSERT_EQUAL_UINT8(10, Config::RFID_TAG_HEX_LEN);
}

void test_Logger_filters_by_level_and_formats_output(void)
{
    Logger::setLevel(Logger::Level::WARN);
    MockHardware::setMillis(1234);

    Logger::info("TEST", "should be filtered");
    TEST_ASSERT_TRUE(Serial.getTxOutput().empty());

    Logger::warn("TEST", "low battery warning");
    TEST_ASSERT_TRUE(Serial.getTxOutput().find("[1234][WRN][TEST] low battery warning") != std::string::npos);

    Serial.clearTx();
    Logger::setLevel(Logger::Level::DEBUG);
    Logger::logf(Logger::Level::DEBUG, "IR", "delta=%d", 345);
    TEST_ASSERT_TRUE(Serial.getTxOutput().find("[1234][DBG][IR] delta=345") != std::string::npos);
}

void test_MockHardware_records_gpio_and_servo_sequence(void)
{
    Servo servo;
    pinMode(Pins::BOOST_RFID_EN, OUTPUT);
    pinMode(Pins::SERVO_EN, OUTPUT);
    pinMode(Pins::SERVO_PWM, OUTPUT);

    digitalWrite(Pins::BOOST_RFID_EN, HIGH);
    delay(50);
    digitalWrite(Pins::SERVO_EN, HIGH);
    servo.attach(Pins::SERVO_PWM);
    servo.write(90);
    servo.detach();
    digitalWrite(Pins::SERVO_PWM, LOW);
    digitalWrite(Pins::SERVO_EN, LOW);

    TEST_ASSERT_EQUAL_INT(OUTPUT, MockHardware::getPinMode(Pins::BOOST_RFID_EN));
    TEST_ASSERT_EQUAL_INT(HIGH, MockHardware::getPinValue(Pins::BOOST_RFID_EN));
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_EN));
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_PWM));
    TEST_ASSERT_FALSE(servo.attached());
    TEST_ASSERT_EQUAL_UINT32(50, millis());
    TEST_ASSERT_TRUE(MockHardware::getEvents().size() >= 8);
}

void test_MockHardware_ir_adc_model_and_preferences_persist(void)
{
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3800, 3200);
    digitalWrite(Pins::IR_LED_DRV, LOW);
    int ambient = analogRead(Pins::IR_ADC);
    digitalWrite(Pins::IR_LED_DRV, HIGH);
    int pulsed = analogRead(Pins::IR_ADC);
    digitalWrite(Pins::IR_LED_DRV, LOW);

    TEST_ASSERT_EQUAL_INT(3800, ambient);
    TEST_ASSERT_EQUAL_INT(3200, pulsed);
    TEST_ASSERT_EQUAL_INT(600, ambient - pulsed);

    // Preferences persistence across instances
    {
        Preferences prefs;
        TEST_ASSERT_TRUE(prefs.begin(Config::NVS_NAMESPACE, false));
        prefs.putUChar("tag_count", 2);
        prefs.putString("tag_0", "0A1B2C3D4E");
        prefs.end();
    }
    {
        Preferences prefs;
        TEST_ASSERT_TRUE(prefs.begin(Config::NVS_NAMESPACE, true));
        TEST_ASSERT_EQUAL_UINT8(2, prefs.getUChar("tag_count", 0));
        TEST_ASSERT_EQUAL_STRING("0A1B2C3D4E", prefs.getString("tag_0", "").c_str());
        prefs.end();
    }
}
