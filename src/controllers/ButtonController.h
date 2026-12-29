#pragma once
#include <Arduino.h>
#include <cstdint>

class ButtonController
{
public:
    struct Events
    {
        bool learnHoldArmed = false;      // Fired once when BTN_LEARN reaches >= 1.0s hold
        bool learnTriggered = false;      // Fired on BTN_LEARN release after 1.0s .. <5.0s
        bool learnShortTap = false;       // Fired on BTN_LEARN release < 1.0s
        bool wipeTriggered = false;       // Fired immediately when BTN_LEARN reaches >= 5.0s hold
        bool overrideShortPress = false;  // Fired on BTN_OVERRIDE release < 1.0s
        bool overrideLongPress = false;   // Fired immediately when BTN_OVERRIDE reaches >= 1.0s hold
    };

    void begin();
    Events update(unsigned long nowMs);

    bool isLearnPressed() const { return learn_.stablePressed; }
    bool isOverridePressed() const { return override_.stablePressed; }
    bool isAnyPressed() const { return learn_.stablePressed || override_.stablePressed; }

private:
    struct DebouncedButton
    {
        int pin = -1;
        bool lastRawPressed = false;
        bool stablePressed = false;
        unsigned long lastRawChangeMs = 0;
        unsigned long pressStartMs = 0;
        bool midHoldFired = false;
        bool longHoldFired = false;
    };

    void initButton(DebouncedButton &btn, int pin, unsigned long nowMs);
    bool readRawPressed(int pin) const;
    void updateDebounce(DebouncedButton &btn, unsigned long nowMs, bool &justPressed, bool &justReleased);

    DebouncedButton learn_{};
    DebouncedButton override_{};
};
