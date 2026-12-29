#include "Arduino.h"

HardwareSerial Serial(0);

namespace MockHardware
{
    namespace
    {
        unsigned long currentMillis = 0;
        unsigned long currentMicros = 0;
        std::map<int, int> pinModes;
        std::map<int, int> pinValues;
        std::map<int, int> analogValues;
        std::vector<Event> eventLog;

        bool irModelEnabled = false;
        int irModelAdcPin = -1;
        int irModelLedPin = -1;
        int irModelAmbient = 0;
        int irModelPulsed = 0;
    } // namespace

    void reset()
    {
        currentMillis = 0;
        currentMicros = 0;
        pinModes.clear();
        pinValues.clear();
        analogValues.clear();
        eventLog.clear();
        irModelEnabled = false;
        irModelAdcPin = -1;
        irModelLedPin = -1;
        irModelAmbient = 0;
        irModelPulsed = 0;
        Serial.reset();
    }

    void setMillis(unsigned long ms)
    {
        currentMillis = ms;
        currentMicros = ms * 1000UL;
    }

    void advanceMillis(unsigned long ms)
    {
        currentMillis += ms;
        currentMicros += ms * 1000UL;
    }

    void setMicros(unsigned long us)
    {
        currentMicros = us;
        currentMillis = us / 1000UL;
    }

    void advanceMicros(unsigned long us)
    {
        currentMicros += us;
        currentMillis = currentMicros / 1000UL;
    }

    int getPinMode(int pin)
    {
        auto it = pinModes.find(pin);
        return (it != pinModes.end()) ? it->second : -1;
    }

    int getPinValue(int pin)
    {
        auto it = pinValues.find(pin);
        return (it != pinValues.end()) ? it->second : LOW;
    }

    void setInputPin(int pin, int value)
    {
        pinValues[pin] = value;
    }

    void setAnalogReadValue(int pin, int value)
    {
        analogValues[pin] = value;
    }

    void setIrAdcModel(int adcPin, int irLedPin, int ambientValue, int pulsedValue)
    {
        irModelEnabled = true;
        irModelAdcPin = adcPin;
        irModelLedPin = irLedPin;
        irModelAmbient = ambientValue;
        irModelPulsed = pulsedValue;
    }

    void clearIrAdcModel()
    {
        irModelEnabled = false;
    }

    void recordEvent(EventType type, int pin, int value)
    {
        eventLog.push_back(Event{type, pin, value, currentMillis});
    }

    const std::vector<Event> &getEvents()
    {
        return eventLog;
    }

    void clearEvents()
    {
        eventLog.clear();
    }

    namespace detail
    {
        void setMode(int pin, int mode)
        {
            pinModes[pin] = mode;
        }

        void setVal(int pin, int val)
        {
            pinValues[pin] = val;
        }

        int readAnalog(int pin)
        {
            if (irModelEnabled && pin == irModelAdcPin)
            {
                return (getPinValue(irModelLedPin) == HIGH) ? irModelPulsed : irModelAmbient;
            }
            auto it = analogValues.find(pin);
            return (it != analogValues.end()) ? it->second : 0;
        }

        unsigned long getMillis() { return currentMillis; }
        unsigned long getMicros() { return currentMicros; }
    } // namespace detail
} // namespace MockHardware

void pinMode(uint8_t pin, uint8_t mode)
{
    MockHardware::detail::setMode(pin, mode);
    MockHardware::recordEvent(MockHardware::EventType::PIN_MODE, pin, mode);
}

void digitalWrite(uint8_t pin, uint8_t val)
{
    MockHardware::detail::setVal(pin, val);
    MockHardware::recordEvent(MockHardware::EventType::DIGITAL_WRITE, pin, val);
}

int digitalRead(uint8_t pin)
{
    return MockHardware::getPinValue(pin);
}

int analogRead(uint8_t pin)
{
    return MockHardware::detail::readAnalog(pin);
}

void delay(unsigned long ms)
{
    MockHardware::recordEvent(MockHardware::EventType::DELAY_MS, -1, static_cast<int>(ms));
    MockHardware::advanceMillis(ms);
}

void delayMicroseconds(unsigned int us)
{
    MockHardware::recordEvent(MockHardware::EventType::DELAY_US, -1, static_cast<int>(us));
    MockHardware::advanceMicros(us);
}

unsigned long millis()
{
    return MockHardware::detail::getMillis();
}

unsigned long micros()
{
    return MockHardware::detail::getMicros();
}
