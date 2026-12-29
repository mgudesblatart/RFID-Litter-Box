#include <unity.h>
#include "test_helpers.h"
#include "config/Config.h"
#include "config/Pins.h"
#include "controllers/ButtonController.h"

namespace
{
    void setBothButtonsReleased()
    {
        MockHardware::setInputPin(Pins::BTN_LEARN, HIGH);
        MockHardware::setInputPin(Pins::BTN_OVERRIDE, HIGH);
    }
} // namespace

void test_Button_rejects_short_bounce_glitches(void)
{
    setBothButtonsReleased();
    ButtonController buttons;
    buttons.begin();

    // 10 ms glitch (< 30 ms debounce) must be ignored
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, LOW);
    ButtonController::Events e1 = buttons.update(10);
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, HIGH);
    ButtonController::Events e2 = buttons.update(20);
    ButtonController::Events e3 = buttons.update(60);

    TEST_ASSERT_FALSE(e1.overrideShortPress);
    TEST_ASSERT_FALSE(e2.overrideShortPress);
    TEST_ASSERT_FALSE(e3.overrideShortPress);
    TEST_ASSERT_FALSE(buttons.isOverridePressed());
}

void test_Button_learn_short_tap_vs_learn_hold_vs_wipe_hold(void)
{
    setBothButtonsReleased();
    ButtonController buttons;
    buttons.begin();

    // 1. Short tap (< 1.0s)
    MockHardware::setInputPin(Pins::BTN_LEARN, LOW);
    buttons.update(100);
    buttons.update(130); // debounced press at t=130
    TEST_ASSERT_TRUE(buttons.isLearnPressed());
    MockHardware::setInputPin(Pins::BTN_LEARN, HIGH);
    buttons.update(400);
    ButtonController::Events tapEv = buttons.update(430);
    TEST_ASSERT_TRUE(tapEv.learnShortTap);
    TEST_ASSERT_FALSE(tapEv.learnTriggered);
    TEST_ASSERT_FALSE(tapEv.wipeTriggered);

    // 2. Learn hold (1.0s .. < 5.0s)
    MockHardware::setInputPin(Pins::BTN_LEARN, LOW);
    buttons.update(1000);
    buttons.update(1030); // pressStart = 1030
    ButtonController::Events armedEv = buttons.update(2030);
    TEST_ASSERT_TRUE(armedEv.learnHoldArmed);
    TEST_ASSERT_FALSE(armedEv.learnTriggered);
    TEST_ASSERT_FALSE(armedEv.wipeTriggered);

    MockHardware::setInputPin(Pins::BTN_LEARN, HIGH);
    buttons.update(2500);
    ButtonController::Events learnRelEv = buttons.update(2530);
    TEST_ASSERT_TRUE(learnRelEv.learnTriggered);
    TEST_ASSERT_FALSE(learnRelEv.learnShortTap);
    TEST_ASSERT_FALSE(learnRelEv.wipeTriggered);

    // 3. Wipe hold (>= 5.0s) fires immediately and does not double-fire on release
    MockHardware::setInputPin(Pins::BTN_LEARN, LOW);
    buttons.update(4000);
    buttons.update(4030); // pressStart = 4030
    ButtonController::Events armed2 = buttons.update(5030);
    TEST_ASSERT_TRUE(armed2.learnHoldArmed);
    ButtonController::Events wipeEv = buttons.update(9030);
    TEST_ASSERT_TRUE(wipeEv.wipeTriggered);

    MockHardware::setInputPin(Pins::BTN_LEARN, HIGH);
    buttons.update(9200);
    ButtonController::Events afterWipeRel = buttons.update(9230);
    TEST_ASSERT_FALSE(afterWipeRel.learnTriggered);
    TEST_ASSERT_FALSE(afterWipeRel.learnShortTap);
    TEST_ASSERT_FALSE(afterWipeRel.wipeTriggered);
}

void test_Button_override_short_press_vs_long_press(void)
{
    setBothButtonsReleased();
    ButtonController buttons;
    buttons.begin();

    // Short press (< 1.0s)
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, LOW);
    buttons.update(100);
    buttons.update(130);
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, HIGH);
    buttons.update(400);
    ButtonController::Events shortEv = buttons.update(430);
    TEST_ASSERT_TRUE(shortEv.overrideShortPress);
    TEST_ASSERT_FALSE(shortEv.overrideLongPress);

    // Long press (>= 1.0s)
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, LOW);
    buttons.update(1000);
    buttons.update(1030);
    ButtonController::Events longEv = buttons.update(2030);
    TEST_ASSERT_TRUE(longEv.overrideLongPress);
    TEST_ASSERT_FALSE(longEv.overrideShortPress);

    // Release after long press must NOT emit short press
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, HIGH);
    buttons.update(2200);
    ButtonController::Events relEv = buttons.update(2230);
    TEST_ASSERT_FALSE(relEv.overrideShortPress);
    TEST_ASSERT_FALSE(relEv.overrideLongPress);
}
