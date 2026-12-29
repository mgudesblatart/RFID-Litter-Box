#include <unity.h>
#include "test_helpers.h"
#include "config/Pins.h"
#include "controllers/OledDisplay.h"

void test_OledDisplay_initializes_verified_pins_and_renders_4_lines(void)
{
    OledDisplay oled;
    TEST_ASSERT_TRUE(oled.isEnabled());

    oled.begin();
    TEST_ASSERT_TRUE(oled.getDriver().isBegun());
    TEST_ASSERT_EQUAL_UINT8(Pins::OLED_SCL, oled.getDriver().getClockPin());
    TEST_ASSERT_EQUAL_UINT8(Pins::OLED_SDA, oled.getDriver().getDataPin());
    TEST_ASSERT_EQUAL_UINT32(400000, oled.getDriver().getBusClock());
    TEST_ASSERT_EQUAL_UINT8(255, oled.getDriver().getContrast());

    OledDisplay::StatusView view{};
    view.stateLabel = "OPEN";
    view.tagCount = 3;
    view.irAmbient = 3850;
    view.irDelta = 410;
    view.lastTagId = "0A1B2C3D4E";
    view.lastEvent = "OK";

    oled.render(view);
    const auto &lines = oled.getDriver().getDrawnLines();
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(lines.size()));
    TEST_ASSERT_TRUE(lines[0].find("OPEN") != std::string::npos);
    TEST_ASSERT_TRUE(lines[0].find("T:3") != std::string::npos);
    TEST_ASSERT_TRUE(lines[1].find("A:3850") != std::string::npos);
    TEST_ASSERT_TRUE(lines[1].find("D:410") != std::string::npos);
    TEST_ASSERT_EQUAL_STRING("0A1B2C3D4E", lines[2].c_str());
    TEST_ASSERT_EQUAL_STRING("OK", lines[3].c_str());

    oled.setPowerSave(true);
    TEST_ASSERT_TRUE(oled.getDriver().isPowerSave());
}
