#pragma once
#include <Arduino.h>
#include <cstdint>
#include "config/Config.h"

class IrSensorController
{
public:
    struct Sample
    {
        int ambient = 0;
        int pulsed = 0;
        int delta = 0;
        bool triggered = false;
    };

    void begin();

    // Performs ambient-rejected reflective IR measurement:
    // 1. Read ambient ADC with IR LED OFF
    // 2. Pulse IR LED HIGH for IR_PULSE_US
    // 3. Read illuminated ADC and turn IR LED LOW immediately
    // 4. delta = max(0, ambient - pulsed) (phototransistor pulls GPIO 0 LOW on reflection)
    Sample sample(uint16_t threshold = Config::DEFAULT_IR_THRESHOLD);

    // Tracks consecutive triggers above threshold for optional noise rejection
    bool checkPresence(uint16_t threshold, uint8_t confirmSamples = Config::DEFAULT_IR_CONFIRM_SAMPLES);

    void resetConfirmCount() { consecutiveTriggers_ = 0; }
    uint8_t getConfirmCount() const { return consecutiveTriggers_; }
    const Sample &getLastSample() const { return lastSample_; }

private:
    int readAveragedAdc() const;

    Sample lastSample_{};
    uint8_t consecutiveTriggers_ = 0;
};
