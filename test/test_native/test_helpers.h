#pragma once

#include "mocks/Arduino.h"
#include "mocks/ESP32Servo.h"
#include "mocks/Preferences.h"
#include "mocks/U8g2lib.h"
#include "mocks/esp_sleep.h"

inline void resetAllMocks()
{
    MockHardware::reset();
    Preferences::resetAll();
    MockSleep::reset();
}
