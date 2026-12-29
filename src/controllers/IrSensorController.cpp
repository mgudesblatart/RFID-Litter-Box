#include "IrSensorController.h"
#include "config/Pins.h"

void IrSensorController::begin()
{
    pinMode(Pins::IR_ADC, INPUT);
    pinMode(Pins::IR_LED_DRV, OUTPUT);
    digitalWrite(Pins::IR_LED_DRV, LOW);
    lastSample_ = Sample{};
    consecutiveTriggers_ = 0;
}

int IrSensorController::readAveragedAdc() const
{
    long sum = 0;
    const uint8_t count = (Config::IR_SAMPLE_AVG_COUNT > 0) ? Config::IR_SAMPLE_AVG_COUNT : 1;
    for (uint8_t i = 0; i < count; ++i)
    {
        sum += analogRead(Pins::IR_ADC);
    }
    return static_cast<int>(sum / count);
}

IrSensorController::Sample IrSensorController::sample(uint16_t threshold)
{
    // Guarantee IR LED is OFF for ambient baseline
    digitalWrite(Pins::IR_LED_DRV, LOW);
    int ambient = readAveragedAdc();

    // Brief 100 us IR pulse (~20 mA through R1=100R)
    digitalWrite(Pins::IR_LED_DRV, HIGH);
    delayMicroseconds(Config::IR_PULSE_US);
    int pulsed = readAveragedAdc();
    digitalWrite(Pins::IR_LED_DRV, LOW);

    // Phototransistor pulls ADC node DOWN against R2 (10k) when IR reflects off fur
    int delta = ambient - pulsed;
    if (delta < 0)
    {
        delta = 0;
    }

    lastSample_.ambient = ambient;
    lastSample_.pulsed = pulsed;
    lastSample_.delta = delta;
    lastSample_.triggered = (delta >= static_cast<int>(threshold));
    return lastSample_;
}

bool IrSensorController::checkPresence(uint16_t threshold, uint8_t confirmSamples)
{
    if (confirmSamples == 0)
    {
        confirmSamples = 1;
    }
    Sample s = sample(threshold);
    if (s.triggered)
    {
        if (consecutiveTriggers_ < 255)
        {
            ++consecutiveTriggers_;
        }
        return consecutiveTriggers_ >= confirmSamples;
    }
    consecutiveTriggers_ = 0;
    return false;
}
