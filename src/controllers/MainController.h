#pragma once
#include <Arduino.h>
#include <cstdint>
#include "config/Config.h"
#include "controllers/ButtonController.h"
#include "controllers/IrSensorController.h"
#include "controllers/LatchServoController.h"
#include "controllers/OledDisplay.h"
#include "controllers/PowerController.h"
#include "controllers/RfidController.h"
#include "controllers/SerialCli.h"
#include "controllers/StatusLedController.h"
#include "controllers/TagStorage.h"

class MainController
{
public:
    enum class State : uint8_t
    {
        BOOT_INIT = 0,
        SLEEP_POLL,
        RFID_SCAN,
        UNLOCKED,
        RELOCKING,
        DENIED_COOLDOWN,
        LEARN_MODE,
        WIPE_TAGS,
        MANUAL_OVERRIDE,
        BENCH_DIAG
    };

    enum class OverrideSubState : uint8_t
    {
        NONE = 0,
        UNLOCKED = 1,
        LOCKED = 2
    };

    explicit MainController(HardwareSerial &rfidUart, Stream &console = Serial);

    void begin();
    void tick();
    void tick(unsigned long nowMs);

    State getState() const { return state_; }
    OverrideSubState getOverrideSubState() const { return overrideSubState_; }
    static const char *stateToShortName(State s);

    void setSleepEnabled(bool enabled) { sleepEnabled_ = enabled; }
    bool isSleepEnabled() const { return sleepEnabled_; }

    // Test & diagnostic accessors
    TagStorage &storage() { return storage_; }
    PowerController &power() { return power_; }
    LatchServoController &latch() { return latch_; }
    StatusLedController &led() { return led_; }
    IrSensorController &ir() { return ir_; }
    OledDisplay &oled() { return oled_; }
    SerialCli &cli() { return cli_; }

    static void resetRtcStateForTest();

private:
    void transitionTo(State nextState, unsigned long nowMs, const char *eventLabel = nullptr);
    void handleButtons(const ButtonController::Events &events, unsigned long nowMs);
    void enterManualOverride(OverrideSubState subState, unsigned long nowMs);
    void toggleManualOverride(unsigned long nowMs);
    void performWipe(unsigned long nowMs);
    void refreshDisplay();

    void tickSleepPoll(unsigned long nowMs);
    void tickRfidScan(unsigned long nowMs);
    void tickUnlocked(unsigned long nowMs);
    void tickRelocking(unsigned long nowMs);
    void tickDeniedCooldown(unsigned long nowMs);
    void tickLearnMode(unsigned long nowMs);
    void tickManualOverride(unsigned long nowMs);
    void tickBenchDiag(unsigned long nowMs);

    static const char *cliStateNameCallback(void *userData);

    PowerController power_;
    IrSensorController ir_;
    RfidController rfid_;
    LatchServoController latch_;
    ButtonController buttons_;
    StatusLedController led_;
    TagStorage storage_;
    OledDisplay oled_;
    SerialCli cli_;

    State state_ = State::BOOT_INIT;
    OverrideSubState overrideSubState_ = OverrideSubState::NONE;
    bool sleepEnabled_ = true;

    unsigned long stateEnterMs_ = 0;
    unsigned long unlockGraceDeadlineMs_ = 0;
    unsigned long lastIrCheckMs_ = 0;
    bool rfidSettled_ = false;
    bool displayDirty_ = true;

    char lastTagId_[Config::RFID_TAG_HEX_LEN + 1] = {0};
    char lastEvent_[20] = "BOOT";
};
