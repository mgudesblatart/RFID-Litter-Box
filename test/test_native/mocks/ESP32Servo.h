#pragma once
#include "Arduino.h"

// Mock ESP32Servo for native Unity tests
class Servo
{
public:
    void setPeriodHertz(int hz) { _periodHz = hz; }

    int attach(int pin, int minUs = 500, int maxUs = 2400)
    {
        _pin = pin;
        _minUs = minUs;
        _maxUs = maxUs;
        _attached = true;
        MockHardware::recordEvent(MockHardware::EventType::SERVO_ATTACH, pin, 1);
        return 1;
    }

    void write(int angle)
    {
        _angle = angle;
        MockHardware::recordEvent(MockHardware::EventType::SERVO_WRITE, _pin, angle);
    }

    void detach()
    {
        int prevPin = _pin;
        _attached = false;
        _pin = -1;
        MockHardware::recordEvent(MockHardware::EventType::SERVO_DETACH, prevPin, 0);
    }

    int read() const { return _angle; }
    bool attached() const { return _attached; }
    int getPin() const { return _pin; }
    int getPeriodHertz() const { return _periodHz; }

private:
    int _pin = -1;
    int _angle = 0;
    int _minUs = 500;
    int _maxUs = 2400;
    int _periodHz = 50;
    bool _attached = false;
};
