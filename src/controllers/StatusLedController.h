#pragma once
#include <Arduino.h>
#include <cstddef>
#include <cstdint>

class StatusLedController
{
public:
    enum class Pattern : uint8_t
    {
        OFF = 0,
        BOOT_READY,
        UNLOCK_OK,
        DENIED,
        LEARN_WAIT_LOOP,
        LEARN_SUCCESS,
        LEARN_FAIL,
        WIPE_CONFIRMED,
        OVERRIDE_UNLOCKED,
        OVERRIDE_LOCKED,
        OVERRIDE_EXIT
    };

    void begin();
    void play(Pattern pattern, unsigned long nowMs = millis());
    void stop();
    void update(unsigned long nowMs);

    bool isBusy() const { return active_ && currentPattern_ != Pattern::OFF; }
    bool isLedOn() const { return ledOn_; }
    Pattern getCurrentPattern() const { return currentPattern_; }

private:
    struct Step
    {
        bool on;
        uint16_t durationMs;
    };

    void setLedHardware(bool on);
    void loadPattern(Pattern pattern, const Step *&steps, size_t &count, bool &loop) const;

    Pattern currentPattern_ = Pattern::OFF;
    const Step *steps_ = nullptr;
    size_t stepCount_ = 0;
    size_t stepIndex_ = 0;
    unsigned long stepStartMs_ = 0;
    bool loop_ = false;
    bool active_ = false;
    bool ledOn_ = false;
};
