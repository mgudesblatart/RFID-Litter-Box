#pragma once
#include <cstdint>
#include <string>
#include <vector>

#ifndef U8G2_R0
#define U8G2_R0 0
#endif
#ifndef U8X8_PIN_NONE
#define U8X8_PIN_NONE 255
#endif

static const uint8_t u8g2_font_5x7_tf[] = {0};
static const uint8_t u8g2_font_6x10_tf[] = {0};

// Minimal mock for U8G2 72x40 SSD1306 display
class U8G2_SSD1306_72X40_ER_F_HW_I2C
{
public:
    U8G2_SSD1306_72X40_ER_F_HW_I2C(int rotation, uint8_t reset, uint8_t clock, uint8_t data)
        : _rotation(rotation), _reset(reset), _clock(clock), _data(data) {}

    bool begin()
    {
        _begun = true;
        return true;
    }

    void setContrast(uint8_t value) { _contrast = value; }
    void setBusClock(uint32_t clockHz) { _busClock = clockHz; }
    void setFont(const uint8_t *font) { (void)font; }
    void clearBuffer() { _lines.clear(); }

    void drawStr(int x, int y, const char *str)
    {
        (void)x;
        (void)y;
        if (str)
        {
            _lines.emplace_back(str);
        }
    }

    void sendBuffer() { ++_sendCount; }
    void setPowerSave(uint8_t isEnable) { _powerSave = (isEnable != 0); }

    bool isBegun() const { return _begun; }
    uint8_t getClockPin() const { return _clock; }
    uint8_t getDataPin() const { return _data; }
    uint32_t getBusClock() const { return _busClock; }
    uint8_t getContrast() const { return _contrast; }
    bool isPowerSave() const { return _powerSave; }
    int getSendCount() const { return _sendCount; }
    const std::vector<std::string> &getDrawnLines() const { return _lines; }

private:
    int _rotation = 0;
    uint8_t _reset = U8X8_PIN_NONE;
    uint8_t _clock = 0;
    uint8_t _data = 0;
    uint8_t _contrast = 0;
    uint32_t _busClock = 0;
    bool _begun = false;
    bool _powerSave = false;
    int _sendCount = 0;
    std::vector<std::string> _lines;
};
