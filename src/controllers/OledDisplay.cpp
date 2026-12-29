#include "OledDisplay.h"
#include <cstdio>

#if defined(ENABLE_OLED_DEBUG) || defined(UNIT_TEST_NATIVE)

void OledDisplay::begin()
{
    u8g2_.begin();
    u8g2_.setBusClock(400000);
    u8g2_.setContrast(255);
    u8g2_.setFont(u8g2_font_5x7_tf);
    initialized_ = true;
}

void OledDisplay::render(const StatusView &view)
{
    if (!initialized_)
    {
        return;
    }

    char line1[20];
    char line2[20];
    char line3[20];
    char line4[20];

    std::snprintf(line1, sizeof(line1), "%-6.6s T:%u",
                  view.stateLabel ? view.stateLabel : "?",
                  static_cast<unsigned int>(view.tagCount));
    std::snprintf(line2, sizeof(line2), "A:%-4d D:%d", view.irAmbient, view.irDelta);
    std::snprintf(line3, sizeof(line3), "%.10s",
                  (view.lastTagId && view.lastTagId[0] != '\0') ? view.lastTagId : "----------");
    std::snprintf(line4, sizeof(line4), "%.12s",
                  (view.lastEvent && view.lastEvent[0] != '\0') ? view.lastEvent : "");

    u8g2_.clearBuffer();
    u8g2_.drawStr(0, 8, line1);
    u8g2_.drawStr(0, 18, line2);
    u8g2_.drawStr(0, 28, line3);
    u8g2_.drawStr(0, 38, line4);
    u8g2_.sendBuffer();
}

void OledDisplay::setPowerSave(bool enable)
{
    if (!initialized_)
    {
        return;
    }
    u8g2_.setPowerSave(enable ? 1 : 0);
}

bool OledDisplay::isEnabled() const
{
    return true;
}

#else

void OledDisplay::begin() {}
void OledDisplay::render(const StatusView &view) { (void)view; }
void OledDisplay::setPowerSave(bool enable) { (void)enable; }
bool OledDisplay::isEnabled() const { return false; }

#endif
