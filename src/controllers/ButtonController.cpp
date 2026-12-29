#include "ButtonController.h"
#include "config/Config.h"
#include "config/Pins.h"

void ButtonController::begin()
{
    const unsigned long nowMs = millis();
    initButton(learn_, Pins::BTN_LEARN, nowMs);
    initButton(override_, Pins::BTN_OVERRIDE, nowMs);
}

void ButtonController::initButton(DebouncedButton &btn, int pin, unsigned long nowMs)
{
    btn.pin = pin;
    // External 10k pull-ups (R7/R8) are installed on Rev 2.1 hardware
    pinMode(pin, INPUT);
    bool pressed = readRawPressed(pin);
    btn.lastRawPressed = pressed;
    btn.stablePressed = pressed;
    btn.lastRawChangeMs = nowMs;
    btn.pressStartMs = pressed ? nowMs : 0;
    btn.midHoldFired = false;
    btn.longHoldFired = false;
}

bool ButtonController::readRawPressed(int pin) const
{
    return digitalRead(pin) == Pins::BUTTON_PRESSED;
}

void ButtonController::updateDebounce(DebouncedButton &btn,
                                      unsigned long nowMs,
                                      bool &justPressed,
                                      bool &justReleased)
{
    justPressed = false;
    justReleased = false;

    bool rawPressed = readRawPressed(btn.pin);
    if (rawPressed != btn.lastRawPressed)
    {
        btn.lastRawPressed = rawPressed;
        btn.lastRawChangeMs = nowMs;
    }

    if ((nowMs - btn.lastRawChangeMs) >= Config::BUTTON_DEBOUNCE_MS)
    {
        if (rawPressed != btn.stablePressed)
        {
            btn.stablePressed = rawPressed;
            if (btn.stablePressed)
            {
                btn.pressStartMs = nowMs;
                btn.midHoldFired = false;
                btn.longHoldFired = false;
                justPressed = true;
            }
            else
            {
                justReleased = true;
            }
        }
    }
}

ButtonController::Events ButtonController::update(unsigned long nowMs)
{
    Events events{};

    // --- BTN_LEARN (GPIO 3): <1s short tap, 1s..5s learn, >=5s wipe ---
    bool learnJustPressed = false;
    bool learnJustReleased = false;
    updateDebounce(learn_, nowMs, learnJustPressed, learnJustReleased);
    (void)learnJustPressed;

    if (learn_.stablePressed)
    {
        unsigned long heldMs = nowMs - learn_.pressStartMs;
        if (!learn_.midHoldFired && heldMs >= Config::BTN_LEARN_HOLD_MS)
        {
            learn_.midHoldFired = true;
            events.learnHoldArmed = true;
        }
        if (!learn_.longHoldFired && heldMs >= Config::BTN_WIPE_HOLD_MS)
        {
            learn_.longHoldFired = true;
            events.wipeTriggered = true;
        }
    }
    else if (learnJustReleased)
    {
        if (learn_.longHoldFired)
        {
            // Wipe already fired while held; do not emit learn or short tap on release
        }
        else if (learn_.midHoldFired)
        {
            events.learnTriggered = true;
        }
        else
        {
            events.learnShortTap = true;
        }
        learn_.midHoldFired = false;
        learn_.longHoldFired = false;
    }

    // --- BTN_OVERRIDE (GPIO 4): <1s toggle lock/unlock, >=1s exit override ---
    bool ovrJustPressed = false;
    bool ovrJustReleased = false;
    updateDebounce(override_, nowMs, ovrJustPressed, ovrJustReleased);
    (void)ovrJustPressed;

    if (override_.stablePressed)
    {
        unsigned long heldMs = nowMs - override_.pressStartMs;
        if (!override_.longHoldFired && heldMs >= Config::BTN_OVERRIDE_LONG_PRESS_MS)
        {
            override_.longHoldFired = true;
            events.overrideLongPress = true;
        }
    }
    else if (ovrJustReleased)
    {
        if (!override_.longHoldFired)
        {
            events.overrideShortPress = true;
        }
        override_.longHoldFired = false;
    }

    return events;
}
