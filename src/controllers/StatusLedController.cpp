#include "StatusLedController.h"
#include "config/Pins.h"

void StatusLedController::begin()
{
    pinMode(Pins::STATUS_LED, OUTPUT);
    stop();
}

void StatusLedController::setLedHardware(bool on)
{
    ledOn_ = on;
    digitalWrite(Pins::STATUS_LED, on ? Pins::STATUS_LED_ON : Pins::STATUS_LED_OFF);
}

void StatusLedController::loadPattern(Pattern pattern, const Step *&steps, size_t &count, bool &loop) const
{
    // Exact blink tables from PRD §3.8
    static const StatusLedController::Step kBootReady[] = {
        {true, 150}};

    static const StatusLedController::Step kUnlockOk[] = {
        {true, 100}, {false, 100}, {true, 100}};

    static const StatusLedController::Step kDenied[] = {
        {true, 600}};

    static const StatusLedController::Step kLearnWaitLoop[] = {
        {true, 250}, {false, 250}};

    static const StatusLedController::Step kLearnSuccess[] = {
        {true, 100}, {false, 100}, {true, 100}, {false, 100}, {true, 100}, {false, 150}, {true, 500}};

    static const StatusLedController::Step kLearnFail[] = {
        {true, 80}, {false, 80}, {true, 80}, {false, 80}, {true, 80}, {false, 80}, {true, 80}};

    static const StatusLedController::Step kWipeConfirmed[] = {
        {true, 100}, {false, 100}, {true, 100}, {false, 100}, {true, 100}, {false, 100}, {true, 100}, {false, 100}, {true, 100}, {false, 150}, {true, 800}};

    static const StatusLedController::Step kOverrideUnlocked[] = {
        {true, 500}, {false, 150}, {true, 150}};

    static const StatusLedController::Step kOverrideLocked[] = {
        {true, 500}};

    static const StatusLedController::Step kOverrideExit[] = {
        {true, 250}, {false, 250}, {true, 250}};

    loop = false;
    switch (pattern)
    {
    case Pattern::BOOT_READY:
        steps = kBootReady;
        count = sizeof(kBootReady) / sizeof(kBootReady[0]);
        break;
    case Pattern::UNLOCK_OK:
        steps = kUnlockOk;
        count = sizeof(kUnlockOk) / sizeof(kUnlockOk[0]);
        break;
    case Pattern::DENIED:
        steps = kDenied;
        count = sizeof(kDenied) / sizeof(kDenied[0]);
        break;
    case Pattern::LEARN_WAIT_LOOP:
        steps = kLearnWaitLoop;
        count = sizeof(kLearnWaitLoop) / sizeof(kLearnWaitLoop[0]);
        loop = true;
        break;
    case Pattern::LEARN_SUCCESS:
        steps = kLearnSuccess;
        count = sizeof(kLearnSuccess) / sizeof(kLearnSuccess[0]);
        break;
    case Pattern::LEARN_FAIL:
        steps = kLearnFail;
        count = sizeof(kLearnFail) / sizeof(kLearnFail[0]);
        break;
    case Pattern::WIPE_CONFIRMED:
        steps = kWipeConfirmed;
        count = sizeof(kWipeConfirmed) / sizeof(kWipeConfirmed[0]);
        break;
    case Pattern::OVERRIDE_UNLOCKED:
        steps = kOverrideUnlocked;
        count = sizeof(kOverrideUnlocked) / sizeof(kOverrideUnlocked[0]);
        break;
    case Pattern::OVERRIDE_LOCKED:
        steps = kOverrideLocked;
        count = sizeof(kOverrideLocked) / sizeof(kOverrideLocked[0]);
        break;
    case Pattern::OVERRIDE_EXIT:
        steps = kOverrideExit;
        count = sizeof(kOverrideExit) / sizeof(kOverrideExit[0]);
        break;
    case Pattern::OFF:
    default:
        steps = nullptr;
        count = 0;
        break;
    }
}

void StatusLedController::play(Pattern pattern, unsigned long nowMs)
{
    if (pattern == Pattern::OFF)
    {
        stop();
        return;
    }

    loadPattern(pattern, steps_, stepCount_, loop_);
    if (!steps_ || stepCount_ == 0)
    {
        stop();
        return;
    }

    currentPattern_ = pattern;
    stepIndex_ = 0;
    stepStartMs_ = nowMs;
    active_ = true;
    setLedHardware(steps_[0].on);
}

void StatusLedController::stop()
{
    currentPattern_ = Pattern::OFF;
    steps_ = nullptr;
    stepCount_ = 0;
    stepIndex_ = 0;
    loop_ = false;
    active_ = false;
    setLedHardware(false);
}

void StatusLedController::update(unsigned long nowMs)
{
    if (!active_ || !steps_ || stepCount_ == 0)
    {
        return;
    }

    while (active_ && (nowMs - stepStartMs_) >= steps_[stepIndex_].durationMs)
    {
        stepStartMs_ += steps_[stepIndex_].durationMs;
        ++stepIndex_;

        if (stepIndex_ >= stepCount_)
        {
            if (loop_)
            {
                stepIndex_ = 0;
                setLedHardware(steps_[0].on);
            }
            else
            {
                stop();
                return;
            }
        }
        else
        {
            setLedHardware(steps_[stepIndex_].on);
        }
    }
}
