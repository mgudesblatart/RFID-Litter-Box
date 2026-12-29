#pragma once
#include <cstdint>
#include "config/Pins.h"

#if defined(ENABLE_OLED_DEBUG) || defined(UNIT_TEST_NATIVE)
#include <U8g2lib.h>
#endif

class OledDisplay
{
public:
    struct StatusView
    {
        const char *stateLabel = "INIT";
        uint8_t tagCount = 0;
        int irAmbient = 0;
        int irDelta = 0;
        const char *lastTagId = "";
        const char *lastEvent = "";
    };

    void begin();
    void render(const StatusView &view);
    void setPowerSave(bool enable);
    bool isEnabled() const;

#if defined(ENABLE_OLED_DEBUG) || defined(UNIT_TEST_NATIVE)
    const U8G2_SSD1306_72X40_ER_F_HW_I2C &getDriver() const { return u8g2_; }
#endif

private:
#if defined(ENABLE_OLED_DEBUG) || defined(UNIT_TEST_NATIVE)
    U8G2_SSD1306_72X40_ER_F_HW_I2C u8g2_{U8G2_R0, U8X8_PIN_NONE, Pins::OLED_SCL, Pins::OLED_SDA};
    bool initialized_ = false;
#endif
};
