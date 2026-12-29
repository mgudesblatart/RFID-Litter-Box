#pragma once
#include <Arduino.h>
#include <ESP32Servo.h>
#include <cstdint>
#include "config/Config.h"
#include "controllers/PowerController.h"

class LatchServoController
{
public:
    enum class Position : uint8_t
    {
        UNKNOWN = 0,
        LOCKED = 1,
        UNLOCKED = 2
    };

    explicit LatchServoController(PowerController &power);

    void begin(uint16_t lockAngle = Config::DEFAULT_LOCK_ANGLE,
               uint16_t unlockAngle = Config::DEFAULT_UNLOCK_ANGLE);

    void setAngles(uint16_t lockAngle, uint16_t unlockAngle);
    uint16_t getLockAngle() const { return lockAngle_; }
    uint16_t getUnlockAngle() const { return unlockAngle_; }

    // Safe power-gated actuation enforcing Rev 2.1 hardware sequencing:
    // Stage 1 ON -> Stage 2 ON -> attach/write -> move delay -> detach -> PWM LOW -> Stage 2 OFF -> Stage 1 OFF (unless kept)
    bool moveToAngle(uint16_t angle, bool keepBoostOn = false);
    bool lock(bool keepBoostOn = false);
    bool unlock(bool keepBoostOn = false);

    Position getPosition() const { return position_; }
    uint16_t getLastAngle() const { return lastAngle_; }

private:
    static uint16_t clampAngle(uint16_t angle);

    PowerController &power_;
    Servo servo_;
    uint16_t lockAngle_ = Config::DEFAULT_LOCK_ANGLE;
    uint16_t unlockAngle_ = Config::DEFAULT_UNLOCK_ANGLE;
    uint16_t lastAngle_ = Config::DEFAULT_LOCK_ANGLE;
    Position position_ = Position::UNKNOWN;
};
