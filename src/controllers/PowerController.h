#pragma once
#include <Arduino.h>
#include <cstdint>

class PowerController
{
public:
    enum class WakeCause : uint8_t
    {
        TIMER = 0,
        BUTTON = 1,
        OTHER = 2
    };

    void begin();

    // Stage 1: VBAT -> DC-DC 5V Boost + Grove 125kHz RFID (GPIO 7)
    void enableBoostRail(bool waitForSettle = true);
    void disableBoostRail();

    // Stage 2: +5.0V -> SG90 Servo (GPIO 10, depends on Stage 1)
    bool enableServoRail(bool autoEnableBoost = true, bool waitForSettle = true);
    void disableServoRail();

    // Guaranteed sleep-safe pin state across all rails and outputs
    void cutAllPower();

    bool isBoostEnabled() const { return boostEnabled_; }
    bool isServoEnabled() const { return servoEnabled_; }

    WakeCause enterLightSleep(uint32_t durationMs, bool enableLearnWake, bool enableOverrideWake);
    void enterDeepSleep(uint32_t durationMs, bool enableOverrideWake);

private:
    bool boostEnabled_ = false;
    bool servoEnabled_ = false;
};
