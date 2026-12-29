#pragma once
#include <Arduino.h>
#include <cstdint>
#include "controllers/IrSensorController.h"
#include "controllers/LatchServoController.h"
#include "controllers/PowerController.h"
#include "controllers/RfidController.h"
#include "controllers/StatusLedController.h"
#include "controllers/TagStorage.h"

class SerialCli
{
public:
    enum class Action : uint8_t
    {
        NONE = 0,
        ENTER_DIAG,
        EXIT_DIAG
    };

    struct Context
    {
        PowerController *power = nullptr;
        IrSensorController *ir = nullptr;
        RfidController *rfid = nullptr;
        LatchServoController *latch = nullptr;
        StatusLedController *led = nullptr;
        TagStorage *storage = nullptr;
        const char *(*getStateName)(void *userData) = nullptr;
        void *userData = nullptr;
    };

    explicit SerialCli(Stream &console = Serial);

    void begin(const Context &ctx);

    // Reads available console bytes and processes complete lines.
    Action poll(unsigned long nowMs);

    // Processes a single line directly (also convenient for unit testing).
    Action processLine(const String &rawLine, unsigned long nowMs);

    // Handles periodic IR streaming when enabled in BENCH_DIAG.
    void tick(unsigned long nowMs);

    bool isIrStreaming() const { return irStreaming_; }
    void stopIrStreaming() { irStreaming_ = false; }
    unsigned long getLastActivityMs() const { return lastActivityMs_; }

private:
    void printHelp();
    void printStatus();
    void handleIrCommand(const String &args);
    void handleRfidCommand(const String &args, unsigned long nowMs);
    void handleServoCommand(const String &args);
    void handlePowerCommand(const String &args);
    void handleTagsCommand(const String &args);
    void handleConfigCommand(const String &args);
    void handleSleepCommand(const String &args);
    void printIrSample(const IrSensorController::Sample &s, uint16_t thresh);

    Stream &console_;
    Context ctx_{};
    String lineBuf_;
    bool irStreaming_ = false;
    unsigned long lastStreamMs_ = 0;
    unsigned long lastActivityMs_ = 0;
};
