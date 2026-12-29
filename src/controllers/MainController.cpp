#include "MainController.h"
#include "utilities/Logger.h"
#include <cstdio>
#include <cstring>
#include <esp_sleep.h>

namespace
{
    // Persists manual override sub-state across ESP32-C3 deep sleep
    RTC_DATA_ATTR uint8_t gRtcOverrideSubState = static_cast<uint8_t>(MainController::OverrideSubState::NONE);
} // namespace

MainController::MainController(HardwareSerial &rfidUart, Stream &console)
    : rfid_(rfidUart), latch_(power_), cli_(console)
{
}

void MainController::resetRtcStateForTest()
{
    gRtcOverrideSubState = static_cast<uint8_t>(OverrideSubState::NONE);
}

const char *MainController::stateToShortName(State s)
{
    switch (s)
    {
    case State::BOOT_INIT:
        return "INIT";
    case State::SLEEP_POLL:
        return "POLL";
    case State::RFID_SCAN:
        return "SCAN";
    case State::UNLOCKED:
        return "OPEN";
    case State::RELOCKING:
        return "LOCK";
    case State::DENIED_COOLDOWN:
        return "DENY";
    case State::LEARN_MODE:
        return "LRN";
    case State::WIPE_TAGS:
        return "WIPE";
    case State::MANUAL_OVERRIDE:
        return "OVR";
    case State::BENCH_DIAG:
        return "DIAG";
    default:
        return "?";
    }
}

const char *MainController::cliStateNameCallback(void *userData)
{
    auto *self = static_cast<MainController *>(userData);
    return self ? stateToShortName(self->getState()) : "?";
}

void MainController::begin()
{
    const unsigned long nowMs = millis();

    power_.begin();
    ir_.begin();
    rfid_.begin();
    buttons_.begin();
    led_.begin();
    storage_.begin();
    oled_.begin();

    const auto &cal = storage_.getCalibration();
    latch_.begin(cal.lockAngle, cal.unlockAngle);

    SerialCli::Context cliCtx{};
    cliCtx.power = &power_;
    cliCtx.ir = &ir_;
    cliCtx.rfid = &rfid_;
    cliCtx.latch = &latch_;
    cliCtx.led = &led_;
    cliCtx.storage = &storage_;
    cliCtx.getStateName = &MainController::cliStateNameCallback;
    cliCtx.userData = this;
    cli_.begin(cliCtx);

    esp_sleep_wakeup_cause_t wakeCause = esp_sleep_get_wakeup_cause();
    if (wakeCause == ESP_SLEEP_WAKEUP_GPIO &&
        gRtcOverrideSubState != static_cast<uint8_t>(OverrideSubState::NONE))
    {
        // Resuming from deep sleep inside Manual Override
        overrideSubState_ = static_cast<OverrideSubState>(gRtcOverrideSubState);
        state_ = State::MANUAL_OVERRIDE;
        stateEnterMs_ = nowMs;
        Logger::info("FSM", "Resumed MANUAL_OVERRIDE from deep sleep");

        // If user tapped BTN_OVERRIDE briefly and already released before boot completed, toggle immediately
        if (!buttons_.isOverridePressed())
        {
            toggleManualOverride(nowMs);
        }
        refreshDisplay();
        return;
    }

    // Cold boot: clear override RTC state and sync mechanical latch to LOCKED
    gRtcOverrideSubState = static_cast<uint8_t>(OverrideSubState::NONE);
    overrideSubState_ = OverrideSubState::NONE;

    Logger::logf(Logger::Level::INFO, "BOOT", "RFID Cat Litter Box v%s (tags=%u)",
                 Config::FIRMWARE_VERSION, static_cast<unsigned int>(storage_.getTagCount()));

    latch_.lock(/*keepBoostOn=*/false);
    led_.play(StatusLedController::Pattern::BOOT_READY, nowMs);
    transitionTo(State::SLEEP_POLL, nowMs, "READY");
    refreshDisplay();
}

void MainController::transitionTo(State nextState, unsigned long nowMs, const char *eventLabel)
{
    state_ = nextState;
    stateEnterMs_ = nowMs;
    rfidSettled_ = false;
    displayDirty_ = true;

    if (eventLabel)
    {
        std::snprintf(lastEvent_, sizeof(lastEvent_), "%s", eventLabel);
    }

    Logger::logf(Logger::Level::INFO, "FSM", "-> %s (%s)", stateToShortName(state_), lastEvent_);
}

void MainController::refreshDisplay()
{
    if (!displayDirty_)
    {
        return;
    }
    OledDisplay::StatusView view{};
    if (state_ == State::MANUAL_OVERRIDE)
    {
        view.stateLabel = (overrideSubState_ == OverrideSubState::UNLOCKED) ? "OVR-U" : "OVR-L";
    }
    else
    {
        view.stateLabel = stateToShortName(state_);
    }
    view.tagCount = storage_.getTagCount();
    view.irAmbient = ir_.getLastSample().ambient;
    view.irDelta = ir_.getLastSample().delta;
    view.lastTagId = lastTagId_;
    view.lastEvent = lastEvent_;
    oled_.render(view);
    displayDirty_ = false;
}

void MainController::enterManualOverride(OverrideSubState subState, unsigned long nowMs)
{
    power_.cutAllPower();
    overrideSubState_ = subState;
    gRtcOverrideSubState = static_cast<uint8_t>(subState);

    if (subState == OverrideSubState::UNLOCKED)
    {
        latch_.unlock(/*keepBoostOn=*/false);
        led_.play(StatusLedController::Pattern::OVERRIDE_UNLOCKED, nowMs);
        transitionTo(State::MANUAL_OVERRIDE, nowMs, "OVR OPEN");
    }
    else
    {
        latch_.lock(/*keepBoostOn=*/false);
        led_.play(StatusLedController::Pattern::OVERRIDE_LOCKED, nowMs);
        transitionTo(State::MANUAL_OVERRIDE, nowMs, "OVR LOCK");
    }
}

void MainController::toggleManualOverride(unsigned long nowMs)
{
    if (overrideSubState_ == OverrideSubState::UNLOCKED)
    {
        enterManualOverride(OverrideSubState::LOCKED, nowMs);
    }
    else
    {
        enterManualOverride(OverrideSubState::UNLOCKED, nowMs);
    }
}

void MainController::performWipe(unsigned long nowMs)
{
    state_ = State::WIPE_TAGS;
    power_.cutAllPower();
    storage_.wipeTags();
    lastTagId_[0] = '\0';

    if (latch_.getPosition() != LatchServoController::Position::LOCKED)
    {
        latch_.lock(/*keepBoostOn=*/false);
    }

    overrideSubState_ = OverrideSubState::NONE;
    gRtcOverrideSubState = static_cast<uint8_t>(OverrideSubState::NONE);

    led_.play(StatusLedController::Pattern::WIPE_CONFIRMED, nowMs);
    transitionTo(State::SLEEP_POLL, nowMs, "WIPED");
}

void MainController::handleButtons(const ButtonController::Events &events, unsigned long nowMs)
{
    // Wipe takes highest priority when BTN_LEARN is held >= 5s
    if (events.wipeTriggered)
    {
        performWipe(nowMs);
        return;
    }

    // Visual cue when BTN_LEARN hold crosses 1.0s arming threshold
    if (events.learnHoldArmed && state_ != State::LEARN_MODE)
    {
        led_.play(StatusLedController::Pattern::LEARN_WAIT_LOOP, nowMs);
    }

    // BTN_LEARN released after 1.0s .. <5.0s -> enter LEARN_MODE
    if (events.learnTriggered && state_ != State::BENCH_DIAG)
    {
        power_.enableBoostRail(true);
        led_.play(StatusLedController::Pattern::LEARN_WAIT_LOOP, nowMs);
        transitionTo(State::LEARN_MODE, nowMs, "SCAN TAG");
        return;
    }

    // BTN_LEARN short tap cancels LEARN_MODE early; ignored in other states
    if (events.learnShortTap && state_ == State::LEARN_MODE)
    {
        power_.disableBoostRail();
        led_.play(StatusLedController::Pattern::LEARN_FAIL, nowMs);
        transitionTo(State::SLEEP_POLL, nowMs, "CANCELLED");
        return;
    }

    // BTN_OVERRIDE long press exits Manual Override back to Auto Locked
    if (events.overrideLongPress && state_ == State::MANUAL_OVERRIDE)
    {
        overrideSubState_ = OverrideSubState::NONE;
        gRtcOverrideSubState = static_cast<uint8_t>(OverrideSubState::NONE);
        led_.play(StatusLedController::Pattern::OVERRIDE_EXIT, nowMs);
        transitionTo(State::RELOCKING, nowMs, "AUTO MODE");
        return;
    }

    // BTN_OVERRIDE short press enters Manual Override (Unlocked) or toggles Lock/Unlock
    if (events.overrideShortPress && state_ != State::BENCH_DIAG)
    {
        if (state_ == State::MANUAL_OVERRIDE)
        {
            toggleManualOverride(nowMs);
        }
        else
        {
            enterManualOverride(OverrideSubState::UNLOCKED, nowMs);
        }
        return;
    }
}

void MainController::tick()
{
    tick(millis());
}

void MainController::tick(unsigned long nowMs)
{
    // 1. Poll Serial CLI (can enter/exit BENCH_DIAG anytime)
    SerialCli::Action cliAction = cli_.poll(nowMs);
    if (cliAction == SerialCli::Action::ENTER_DIAG && state_ != State::BENCH_DIAG)
    {
        transitionTo(State::BENCH_DIAG, nowMs, "CLI");
    }
    else if (cliAction == SerialCli::Action::EXIT_DIAG && state_ == State::BENCH_DIAG)
    {
        transitionTo(State::SLEEP_POLL, nowMs, "POLL");
    }

    // 2. Update non-blocking status LED
    led_.update(nowMs);

    // 3. Update debounced buttons & handle transitions
    ButtonController::Events btnEvents = buttons_.update(nowMs);
    handleButtons(btnEvents, nowMs);

    // 4. Execute current FSM state
    switch (state_)
    {
    case State::SLEEP_POLL:
        tickSleepPoll(nowMs);
        break;
    case State::RFID_SCAN:
        tickRfidScan(nowMs);
        break;
    case State::UNLOCKED:
        tickUnlocked(nowMs);
        break;
    case State::RELOCKING:
        tickRelocking(nowMs);
        break;
    case State::DENIED_COOLDOWN:
        tickDeniedCooldown(nowMs);
        break;
    case State::LEARN_MODE:
        tickLearnMode(nowMs);
        break;
    case State::MANUAL_OVERRIDE:
        tickManualOverride(nowMs);
        break;
    case State::BENCH_DIAG:
        tickBenchDiag(nowMs);
        break;
    case State::BOOT_INIT:
    case State::WIPE_TAGS:
    default:
        transitionTo(State::SLEEP_POLL, nowMs, "POLL");
        break;
    }

    // 5. Refresh optional 0.42" OLED if state/data changed
    refreshDisplay();
}

void MainController::tickSleepPoll(unsigned long nowMs)
{
    // While LED cue is playing or user is holding a button, stay awake and responsive
    if (led_.isBusy() || buttons_.isAnyPressed())
    {
        return;
    }

    const auto &cal = storage_.getCalibration();
    bool present = ir_.checkPresence(cal.irThreshold, Config::DEFAULT_IR_CONFIRM_SAMPLES);
    displayDirty_ = true;

    if (present)
    {
        ir_.resetConfirmCount();
        power_.enableBoostRail(true);
        transitionTo(State::RFID_SCAN, nowMs, "IR TRIG");
        return;
    }

    if (sleepEnabled_)
    {
        refreshDisplay();
        power_.enterLightSleep(Config::POLL_INTERVAL_MS, /*learnWake=*/true, /*overrideWake=*/true);
    }
}

void MainController::tickRfidScan(unsigned long nowMs)
{
    if (!rfidSettled_)
    {
        if ((nowMs - stateEnterMs_) < Config::RFID_STARTUP_MS)
        {
            return;
        }
        rfid_.flush();
        rfidSettled_ = true;
    }

    RfidController::ReadResult res{};
    if (rfid_.poll(res))
    {
        std::memcpy(lastTagId_, res.tagId, sizeof(lastTagId_));
        if (storage_.isAuthorized(res.tagId))
        {
            Logger::logf(Logger::Level::INFO, "RFID", "Authorized tag: %s", res.tagId);
            latch_.unlock(/*keepBoostOn=*/false);
            power_.disableBoostRail();
            led_.play(StatusLedController::Pattern::UNLOCK_OK, nowMs);

            const auto &cal = storage_.getCalibration();
            unlockGraceDeadlineMs_ = nowMs + cal.unlockGraceMs;
            lastIrCheckMs_ = nowMs;
            transitionTo(State::UNLOCKED, nowMs, "OK");
        }
        else
        {
            Logger::logf(Logger::Level::WARN, "RFID", "Unauthorized tag: %s", res.tagId);
            power_.disableBoostRail();
            led_.play(StatusLedController::Pattern::DENIED, nowMs);
            transitionTo(State::DENIED_COOLDOWN, nowMs, "NO MATCH");
        }
        return;
    }

    if ((nowMs - stateEnterMs_) >= (Config::RFID_STARTUP_MS + Config::RFID_SCAN_WINDOW_MS))
    {
        Logger::info("RFID", "Scan window timed out");
        power_.disableBoostRail();
        transitionTo(State::DENIED_COOLDOWN, nowMs, "TIMEOUT");
    }
}

void MainController::tickUnlocked(unsigned long nowMs)
{
    const auto &cal = storage_.getCalibration();
    const unsigned long elapsed = nowMs - stateEnterMs_;

    if (elapsed >= cal.unlockMaxMs)
    {
        transitionTo(State::RELOCKING, nowMs, "MAX CAP");
        return;
    }

    if ((nowMs - lastIrCheckMs_) >= Config::POLL_INTERVAL_MS)
    {
        lastIrCheckMs_ = nowMs;
        IrSensorController::Sample s = ir_.sample(cal.irThreshold);
        displayDirty_ = true;
        if (s.triggered)
        {
            unsigned long extended = nowMs + cal.unlockGraceMs;
            unsigned long maxDeadline = stateEnterMs_ + cal.unlockMaxMs;
            unlockGraceDeadlineMs_ = (extended < maxDeadline) ? extended : maxDeadline;
        }
    }

    if (nowMs >= unlockGraceDeadlineMs_)
    {
        transitionTo(State::RELOCKING, nowMs, "RELOCK");
        return;
    }

    if (sleepEnabled_ && !led_.isBusy() && !buttons_.isAnyPressed())
    {
        refreshDisplay();
        power_.enterLightSleep(Config::POLL_INTERVAL_MS, true, true);
    }
}

void MainController::tickRelocking(unsigned long nowMs)
{
    latch_.lock(/*keepBoostOn=*/false);
    transitionTo(State::SLEEP_POLL, nowMs, "LOCKED");
}

void MainController::tickDeniedCooldown(unsigned long nowMs)
{
    power_.disableBoostRail();

    const unsigned long elapsed = nowMs - stateEnterMs_;
    if (elapsed >= Config::DENIED_COOLDOWN_MS)
    {
        const auto &cal = storage_.getCalibration();
        IrSensorController::Sample s = ir_.sample(cal.irThreshold);
        displayDirty_ = true;
        if (!s.triggered || elapsed >= Config::DENIED_MAX_WAIT_MS)
        {
            transitionTo(State::SLEEP_POLL, nowMs, "POLL");
            return;
        }
    }

    if (sleepEnabled_ && !led_.isBusy() && !buttons_.isAnyPressed())
    {
        refreshDisplay();
        power_.enterLightSleep(Config::POLL_INTERVAL_MS, true, true);
    }
}

void MainController::tickLearnMode(unsigned long nowMs)
{
    if (!rfidSettled_)
    {
        if ((nowMs - stateEnterMs_) < Config::RFID_STARTUP_MS)
        {
            return;
        }
        rfid_.flush();
        rfidSettled_ = true;
    }

    RfidController::ReadResult res{};
    if (rfid_.poll(res))
    {
        std::memcpy(lastTagId_, res.tagId, sizeof(lastTagId_));
        power_.disableBoostRail();

        auto addRes = storage_.addTag(res.tagId);
        if (addRes == TagStorage::AddResult::ADDED || addRes == TagStorage::AddResult::ALREADY_EXISTS)
        {
            Logger::logf(Logger::Level::INFO, "LEARN", "Enrolled tag: %s", res.tagId);
            led_.play(StatusLedController::Pattern::LEARN_SUCCESS, nowMs);
            transitionTo(State::SLEEP_POLL, nowMs, "SAVED");
        }
        else
        {
            Logger::warn("LEARN", "Tag storage full or invalid");
            led_.play(StatusLedController::Pattern::LEARN_FAIL, nowMs);
            transitionTo(State::SLEEP_POLL, nowMs, "FULL");
        }
        return;
    }

    if ((nowMs - stateEnterMs_) >= (Config::RFID_STARTUP_MS + Config::LEARN_TIMEOUT_MS))
    {
        Logger::info("LEARN", "Enroll timed out");
        power_.disableBoostRail();
        led_.play(StatusLedController::Pattern::LEARN_FAIL, nowMs);
        transitionTo(State::SLEEP_POLL, nowMs, "LRN TOUT");
    }
}

void MainController::tickManualOverride(unsigned long nowMs)
{
    (void)nowMs;
    // Wait for LED cue to finish and button to be released before entering deep sleep
    if (led_.isBusy() || buttons_.isAnyPressed())
    {
        return;
    }

    if (sleepEnabled_)
    {
        refreshDisplay();
        oled_.setPowerSave(true);
        // Deep sleep with GPIO-only wake on BTN_OVERRIDE (IR & RFID paused)
        power_.enterDeepSleep(/*durationMs=*/0, /*enableOverrideWake=*/true);
    }
}

void MainController::tickBenchDiag(unsigned long nowMs)
{
    cli_.tick(nowMs);

    if ((nowMs - cli_.getLastActivityMs()) >= Config::BENCH_DIAG_IDLE_TIMEOUT_MS)
    {
        cli_.stopIrStreaming();
        power_.cutAllPower();
        transitionTo(State::SLEEP_POLL, nowMs, "CLI TOUT");
    }
}
