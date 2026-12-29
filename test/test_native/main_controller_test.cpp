#include <unity.h>
#include <cstdio>
#include <cstring>
#include "test_helpers.h"
#include "config/Config.h"
#include "config/Pins.h"
#include "controllers/MainController.h"

namespace
{
    void setButtonsReleased()
    {
        MockHardware::setInputPin(Pins::BTN_LEARN, HIGH);
        MockHardware::setInputPin(Pins::BTN_OVERRIDE, HIGH);
    }

    void setIrClear()
    {
        MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3900, 3880);
    }

    void setIrDetected()
    {
        MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3900, 3300);
    }

    void injectValidTag(HardwareSerial &uart, const char *tagHex10)
    {
        uint8_t bytes[5] = {0};
        for (int i = 0; i < 5; ++i)
        {
            unsigned int v = 0;
            std::sscanf(tagHex10 + i * 2, "%2x", &v);
            bytes[i] = static_cast<uint8_t>(v);
        }
        uint8_t chk = RfidController::computeXorChecksum(bytes);
        uint8_t frame[14];
        frame[0] = Config::RFID_STX;
        std::memcpy(frame + 1, tagHex10, 10);
        char c[3];
        std::snprintf(c, sizeof(c), "%02X", chk);
        frame[11] = static_cast<uint8_t>(c[0]);
        frame[12] = static_cast<uint8_t>(c[1]);
        frame[13] = Config::RFID_ETX;
        uart.injectRxBytes(frame, sizeof(frame));
    }
} // namespace

void test_MainController_cold_boot_locks_latch_and_enters_sleep_poll(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.begin();

    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::LOCKED),
                          static_cast<int>(ctrl.latch().getPosition()));
    TEST_ASSERT_FALSE(ctrl.power().isBoostEnabled());
    TEST_ASSERT_FALSE(ctrl.power().isServoEnabled());
    TEST_ASSERT_TRUE(ctrl.led().isBusy()); // BOOT_READY blink playing
}

void test_MainController_authorized_tag_unlocks_extends_on_ir_and_relocks_at_max_cap(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.setSleepEnabled(false);
    ctrl.begin();
    ctrl.storage().addTag("0A1B2C3D4E");

    // Finish boot LED cue
    ctrl.tick(1000);
    TEST_ASSERT_FALSE(ctrl.led().isBusy());

    // Cat enters tunnel -> IR trigger -> RFID_SCAN
    setIrDetected();
    ctrl.tick(1250);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::RFID_SCAN),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_TRUE(ctrl.power().isBoostEnabled());

    // After RFID startup settle, inject authorized tag
    ctrl.tick(1250 + Config::RFID_STARTUP_MS);
    injectValidTag(rfidUart, "0A1B2C3D4E");
    ctrl.tick(1250 + Config::RFID_STARTUP_MS + 50);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::UNLOCKED),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::UNLOCKED),
                          static_cast<int>(ctrl.latch().getPosition()));
    TEST_ASSERT_FALSE(ctrl.power().isBoostEnabled());
    TEST_ASSERT_FALSE(ctrl.power().isServoEnabled());

    // Keep IR detected past normal 6s grace -> stays UNLOCKED due to IR extension
    const unsigned long unlockEnter = 1250 + Config::RFID_STARTUP_MS + 50;
    for (unsigned long t = unlockEnter + 1000; t < unlockEnter + 12000; t += 1000)
    {
        ctrl.tick(t);
    }
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::UNLOCKED),
                          static_cast<int>(ctrl.getState()));

    // Hit hard UNLOCK_MAX_MS cap (25s) -> transitions to RELOCKING -> SLEEP_POLL
    ctrl.tick(unlockEnter + Config::DEFAULT_UNLOCK_MAX_MS);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::RELOCKING),
                          static_cast<int>(ctrl.getState()));

    setIrClear();
    ctrl.tick(unlockEnter + Config::DEFAULT_UNLOCK_MAX_MS + 50);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::LOCKED),
                          static_cast<int>(ctrl.latch().getPosition()));
}

void test_MainController_unauthorized_tag_enters_denied_cooldown_until_ir_clears(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.setSleepEnabled(false);
    ctrl.begin();
    ctrl.storage().addTag("0A1B2C3D4E");
    ctrl.tick(1000);

    // Resident cat triggers IR and scans unauthorized tag
    setIrDetected();
    ctrl.tick(1250);
    ctrl.tick(1250 + Config::RFID_STARTUP_MS);
    injectValidTag(rfidUart, "9999999999");
    const unsigned long denyTime = 1250 + Config::RFID_STARTUP_MS + 50;
    ctrl.tick(denyTime);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::DENIED_COOLDOWN),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::LOCKED),
                          static_cast<int>(ctrl.latch().getPosition()));
    TEST_ASSERT_FALSE(ctrl.power().isBoostEnabled());

    // Still in cooldown while IR stays blocked after 3s
    ctrl.tick(denyTime + Config::DENIED_COOLDOWN_MS + 100);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::DENIED_COOLDOWN),
                          static_cast<int>(ctrl.getState()));

    // Once cat leaves tunnel (IR clear), returns to SLEEP_POLL
    setIrClear();
    ctrl.tick(denyTime + Config::DENIED_COOLDOWN_MS + 350);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(ctrl.getState()));
}

void test_MainController_learn_mode_enrolls_new_tag_and_short_tap_cancels(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.setSleepEnabled(false);
    ctrl.begin();
    ctrl.tick(1000);

    // Hold BTN_LEARN for 1.5s then release -> enters LEARN_MODE
    MockHardware::setInputPin(Pins::BTN_LEARN, LOW);
    ctrl.tick(2000);
    ctrl.tick(2030); // debounced press
    ctrl.tick(3030); // armed
    TEST_ASSERT_EQUAL_INT(static_cast<int>(StatusLedController::Pattern::LEARN_WAIT_LOOP),
                          static_cast<int>(ctrl.led().getCurrentPattern()));

    MockHardware::setInputPin(Pins::BTN_LEARN, HIGH);
    ctrl.tick(3500);
    ctrl.tick(3530); // released -> LEARN_MODE
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::LEARN_MODE),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_TRUE(ctrl.power().isBoostEnabled());

    // Wait startup settle, inject new tag -> saved to NVS!
    ctrl.tick(3530 + Config::RFID_STARTUP_MS);
    injectValidTag(rfidUart, "ABCDEF0123");
    ctrl.tick(3530 + Config::RFID_STARTUP_MS + 50);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_TRUE(ctrl.storage().isAuthorized("ABCDEF0123"));
    TEST_ASSERT_FALSE(ctrl.power().isBoostEnabled());
}

void test_MainController_wipe_hold_clears_tags_and_locks_latch(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.setSleepEnabled(false);
    ctrl.begin();
    ctrl.storage().addTag("1111111111");
    ctrl.storage().addTag("2222222222");
    TEST_ASSERT_EQUAL_UINT8(2, ctrl.storage().getTagCount());
    ctrl.tick(1000);

    // Hold BTN_LEARN >= 5.0s -> immediate wipe
    MockHardware::setInputPin(Pins::BTN_LEARN, LOW);
    ctrl.tick(2000);
    ctrl.tick(2030);
    ctrl.tick(7030);

    TEST_ASSERT_EQUAL_UINT8(0, ctrl.storage().getTagCount());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(StatusLedController::Pattern::WIPE_CONFIRMED),
                          static_cast<int>(ctrl.led().getCurrentPattern()));
}

void test_MainController_manual_override_toggles_sleeps_deep_and_long_press_exits(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.setSleepEnabled(true);
    ctrl.begin();
    ctrl.tick(1000); // finish boot cue (also enters 1 light sleep)

    // Short press BTN_OVERRIDE -> MANUAL_OVERRIDE (UNLOCKED)
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, LOW);
    ctrl.tick(2000);
    ctrl.tick(2030);
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, HIGH);
    ctrl.tick(2200);
    ctrl.tick(2230);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::MANUAL_OVERRIDE),
                          static_cast<int>(ctrl.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::OverrideSubState::UNLOCKED),
                          static_cast<int>(ctrl.getOverrideSubState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::UNLOCKED),
                          static_cast<int>(ctrl.latch().getPosition()));

    // Once LED cue finishes, enters deep sleep with GPIO wake (IR polling paused)
    ctrl.tick(4000);
    TEST_ASSERT_EQUAL_INT(1, MockSleep::state().deepSleepCount);
    TEST_ASSERT_EQUAL_UINT64((1ULL << Pins::BTN_OVERRIDE), MockSleep::state().deepSleepGpioMask);

    // Simulate wake from deep sleep with quick button tap (already released on boot) -> toggles to LOCKED
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_GPIO;
    MainController resumed(rfidUart, console);
    resumed.setSleepEnabled(false);
    resumed.begin();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::MANUAL_OVERRIDE),
                          static_cast<int>(resumed.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::OverrideSubState::LOCKED),
                          static_cast<int>(resumed.getOverrideSubState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::LOCKED),
                          static_cast<int>(resumed.latch().getPosition()));

    // Long press BTN_OVERRIDE (>= 1s) exits override -> RELOCKING (immediate) -> SLEEP_POLL
    MockHardware::setInputPin(Pins::BTN_OVERRIDE, LOW);
    resumed.tick(5000);
    resumed.tick(5030);
    resumed.tick(6030);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(resumed.getState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::OverrideSubState::NONE),
                          static_cast<int>(resumed.getOverrideSubState()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(LatchServoController::Position::LOCKED),
                          static_cast<int>(resumed.latch().getPosition()));
}

void test_MainController_bench_diag_pauses_sleep_and_exits_cleanly(void)
{
    MainController::resetRtcStateForTest();
    setButtonsReleased();
    setIrClear();
    MockSleep::state().nextWakeupCause = ESP_SLEEP_WAKEUP_UNDEFINED;

    HardwareSerial rfidUart(1);
    HardwareSerial console(0);
    MainController ctrl(rfidUart, console);
    ctrl.setSleepEnabled(true);
    ctrl.begin();
    ctrl.tick(1000);

    int sleepsBefore = MockSleep::state().lightSleepCount;
    console.injectRxString("status\n");
    ctrl.tick(2000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::BENCH_DIAG),
                          static_cast<int>(ctrl.getState()));

    // No sleep happens while in BENCH_DIAG
    ctrl.tick(3000);
    TEST_ASSERT_EQUAL_INT(sleepsBefore, MockSleep::state().lightSleepCount);

    console.injectRxString("exit\n");
    ctrl.tick(4000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MainController::State::SLEEP_POLL),
                          static_cast<int>(ctrl.getState()));
}
