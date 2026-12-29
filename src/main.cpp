#include <Arduino.h>
#include "config/Config.h"
#include "controllers/MainController.h"

namespace
{
    // UART1 mapped to RX=GPIO 20, TX=-1 so UART never interferes with GPIO 21 (IR_LED_DRV)
    HardwareSerial rfidUart(1);
    MainController controller(rfidUart, Serial);
} // namespace

void setup()
{
#ifndef UNIT_TEST_NATIVE
    // 80 MHz cuts active current while keeping UART, ADC, I2C, and LEDC crisp
    setCpuFrequencyMhz(80);
#endif

    Serial.begin(Config::SERIAL_BAUD_RATE);
    controller.begin();
}

void loop()
{
    controller.tick();
    // Small yield when awake (e.g., during RFID_SCAN, LEARN_MODE, LED cue, or BENCH_DIAG)
    delay(5);
}
