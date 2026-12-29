#include "LatchServoController.h"
#include "config/Pins.h"

LatchServoController::LatchServoController(PowerController &power) : power_(power) {}

uint16_t LatchServoController::clampAngle(uint16_t angle)
{
    if (angle > Config::SERVO_MAX_ANGLE)
    {
        return Config::SERVO_MAX_ANGLE;
    }
    return angle;
}

void LatchServoController::begin(uint16_t lockAngle, uint16_t unlockAngle)
{
    setAngles(lockAngle, unlockAngle);
    pinMode(Pins::SERVO_PWM, OUTPUT);
    digitalWrite(Pins::SERVO_PWM, LOW);
    position_ = Position::UNKNOWN;
}

void LatchServoController::setAngles(uint16_t lockAngle, uint16_t unlockAngle)
{
    lockAngle_ = clampAngle(lockAngle);
    unlockAngle_ = clampAngle(unlockAngle);
}

bool LatchServoController::moveToAngle(uint16_t angle, bool keepBoostOn)
{
    const uint16_t target = clampAngle(angle);
    const bool boostWasOn = power_.isBoostEnabled();

    // 1. Power Stage 1 (if needed) then Stage 2
    if (!power_.enableServoRail(/*autoEnableBoost=*/true, /*waitForSettle=*/true))
    {
        return false;
    }

    // 2. Attach PWM and drive servo to target angle
    servo_.setPeriodHertz(50);
    servo_.attach(Pins::SERVO_PWM, 500, 2400);
    servo_.write(static_cast<int>(target));
    delay(Config::SERVO_MOVE_MS);

    // 3. Anti-backfeed shutdown: detach PWM and drive GPIO 1 LOW BEFORE cutting Stage 2 power
    servo_.detach();
    pinMode(Pins::SERVO_PWM, OUTPUT);
    digitalWrite(Pins::SERVO_PWM, LOW);

    // 4. Cut Stage 2 power; cut Stage 1 if we turned it on solely for this move
    power_.disableServoRail();
    if (!keepBoostOn && !boostWasOn)
    {
        power_.disableBoostRail();
    }

    lastAngle_ = target;
    return true;
}

bool LatchServoController::lock(bool keepBoostOn)
{
    if (!moveToAngle(lockAngle_, keepBoostOn))
    {
        return false;
    }
    position_ = Position::LOCKED;
    return true;
}

bool LatchServoController::unlock(bool keepBoostOn)
{
    if (!moveToAngle(unlockAngle_, keepBoostOn))
    {
        return false;
    }
    position_ = Position::UNLOCKED;
    return true;
}
