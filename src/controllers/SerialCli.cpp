#include "SerialCli.h"
#include "config/Config.h"
#include "config/Pins.h"
#include <cstdio>

namespace
{
    void splitFirstToken(const String &input, String &first, String &rest)
    {
        String trimmed = input;
        trimmed.trim();
        int sp = trimmed.indexOf(' ');
        if (sp < 0)
        {
            first = trimmed;
            rest = "";
        }
        else
        {
            first = trimmed.substring(0, sp);
            rest = trimmed.substring(sp + 1);
            rest.trim();
        }
    }
} // namespace

SerialCli::SerialCli(Stream &console) : console_(console) {}

void SerialCli::begin(const Context &ctx)
{
    ctx_ = ctx;
    lineBuf_ = "";
    irStreaming_ = false;
    lastStreamMs_ = 0;
    lastActivityMs_ = millis();
}

SerialCli::Action SerialCli::poll(unsigned long nowMs)
{
    Action result = Action::NONE;
    while (console_.available() > 0)
    {
        int ch = console_.read();
        if (ch < 0)
        {
            break;
        }
        if (ch == '\r' || ch == '\n')
        {
            if (lineBuf_.length() > 0)
            {
                Action lineAction = processLine(lineBuf_, nowMs);
                lineBuf_ = "";
                if (lineAction != Action::NONE)
                {
                    result = lineAction;
                }
            }
        }
        else if (lineBuf_.length() < 120)
        {
            lineBuf_ += static_cast<char>(ch);
        }
    }
    return result;
}

void SerialCli::tick(unsigned long nowMs)
{
    if (!irStreaming_ || !ctx_.ir || !ctx_.storage)
    {
        return;
    }
    if ((nowMs - lastStreamMs_) >= Config::POLL_INTERVAL_MS)
    {
        lastStreamMs_ = nowMs;
        uint16_t thresh = ctx_.storage->getCalibration().irThreshold;
        IrSensorController::Sample s = ctx_.ir->sample(thresh);
        printIrSample(s, thresh);
    }
}

void SerialCli::printIrSample(const IrSensorController::Sample &s, uint16_t thresh)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "IR ambient=%d pulsed=%d delta=%d thresh=%u triggered=%s",
                  s.ambient, s.pulsed, s.delta,
                  static_cast<unsigned int>(thresh),
                  s.triggered ? "YES" : "NO");
    console_.println(buf);
}

void SerialCli::printHelp()
{
    console_.println("=== RFID Litter Box Bench CLI ===");
    console_.println("  help | status | exit");
    console_.println("  ir sample | ir stream <on|off>");
    console_.println("  rfid scan [ms]");
    console_.println("  servo lock | servo unlock | servo move <0-180>");
    console_.println("  servo set-lock <0-180> | servo set-unlock <0-180>");
    console_.println("  power boost <0|1> | power servo <0|1>");
    console_.println("  led test");
    console_.println("  tags list | tags add <10HEX> | tags remove <10HEX> | tags wipe");
    console_.println("  config get | config set <ir_thresh|grace_ms|max_unlock_ms> <val> | config reset");
    console_.println("  sleep deep <sec> | sleep light <sec>");
}

void SerialCli::printStatus()
{
    const char *stateName = (ctx_.getStateName) ? ctx_.getStateName(ctx_.userData) : "UNKNOWN";
    const auto &cal = ctx_.storage->getCalibration();
    const auto &ir = ctx_.ir->getLastSample();

    char buf[160];
    std::snprintf(buf, sizeof(buf),
                  "STATE=%s FW=%s BOOST=%d SERVO=%d TAGS=%u/%u",
                  stateName, Config::FIRMWARE_VERSION,
                  ctx_.power->isBoostEnabled() ? 1 : 0,
                  ctx_.power->isServoEnabled() ? 1 : 0,
                  static_cast<unsigned int>(ctx_.storage->getTagCount()),
                  static_cast<unsigned int>(Config::MAX_AUTHORIZED_TAGS));
    console_.println(buf);

    std::snprintf(buf, sizeof(buf),
                  "CAL lock=%u unlock=%u ir_thresh=%u grace_ms=%lu max_unlock_ms=%lu",
                  static_cast<unsigned int>(cal.lockAngle),
                  static_cast<unsigned int>(cal.unlockAngle),
                  static_cast<unsigned int>(cal.irThreshold),
                  static_cast<unsigned long>(cal.unlockGraceMs),
                  static_cast<unsigned long>(cal.unlockMaxMs));
    console_.println(buf);

    std::snprintf(buf, sizeof(buf),
                  "LAST_IR ambient=%d pulsed=%d delta=%d",
                  ir.ambient, ir.pulsed, ir.delta);
    console_.println(buf);
}

void SerialCli::handleIrCommand(const String &args)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    if (sub.equalsIgnoreCase("sample"))
    {
        uint16_t thresh = ctx_.storage->getCalibration().irThreshold;
        IrSensorController::Sample s = ctx_.ir->sample(thresh);
        printIrSample(s, thresh);
    }
    else if (sub.equalsIgnoreCase("stream"))
    {
        if (rest.equalsIgnoreCase("on"))
        {
            irStreaming_ = true;
            lastStreamMs_ = 0;
            console_.println("IR stream ON");
        }
        else if (rest.equalsIgnoreCase("off"))
        {
            irStreaming_ = false;
            console_.println("IR stream OFF");
        }
        else
        {
            console_.println("Usage: ir stream <on|off>");
        }
    }
    else
    {
        console_.println("Usage: ir sample | ir stream <on|off>");
    }
}

void SerialCli::handleRfidCommand(const String &args, unsigned long nowMs)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    if (!sub.equalsIgnoreCase("scan"))
    {
        console_.println("Usage: rfid scan [ms]");
        return;
    }

    uint32_t windowMs = 3000;
    if (rest.length() > 0)
    {
        int parsed = rest.toInt();
        if (parsed > 0 && parsed <= 30000)
        {
            windowMs = static_cast<uint32_t>(parsed);
        }
    }

    console_.println("RFID scan: enabling Stage 1 (Boost + Grove 125kHz)...");
    ctx_.rfid->resetParser();
    ctx_.power->enableBoostRail(true);
    delay(Config::RFID_STARTUP_MS);

    (void)nowMs;
    unsigned long startMs = millis();

    bool decoded = false;
    bool sawChecksumErr = false;
    RfidController::ReadResult res{};

    while ((millis() - startMs) < windowMs)
    {
        if (ctx_.rfid->poll(res))
        {
            decoded = true;
            break;
        }
        if (res.checksumError)
        {
            sawChecksumErr = true;
        }
        delay(10);
    }

    ctx_.power->disableBoostRail();

    if (decoded)
    {
        bool auth = ctx_.storage->isAuthorized(res.tagId);
        char buf[128];
        std::snprintf(buf, sizeof(buf), "RFID VALID tag=%s authorized=%s",
                      res.tagId, auth ? "YES" : "NO");
        console_.println(buf);
    }
    else if (sawChecksumErr)
    {
        console_.println("RFID ERROR: frame received but XOR checksum failed");
    }
    else
    {
        console_.println("RFID TIMEOUT: no valid EM4100/EM4200 frame received");
    }
}

void SerialCli::handleServoCommand(const String &args)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    if (sub.equalsIgnoreCase("lock"))
    {
        ctx_.latch->lock(false);
        console_.println("Servo moved to LOCK angle");
    }
    else if (sub.equalsIgnoreCase("unlock"))
    {
        ctx_.latch->unlock(false);
        console_.println("Servo moved to UNLOCK angle");
    }
    else if (sub.equalsIgnoreCase("move") && rest.length() > 0)
    {
        int angle = rest.toInt();
        if (angle < 0 || angle > 180)
        {
            console_.println("ERR: angle must be 0..180");
            return;
        }
        ctx_.latch->moveToAngle(static_cast<uint16_t>(angle), false);
        char buf[48];
        std::snprintf(buf, sizeof(buf), "Servo moved to %d deg", angle);
        console_.println(buf);
    }
    else if (sub.equalsIgnoreCase("set-lock") && rest.length() > 0)
    {
        int angle = rest.toInt();
        if (angle < 0 || angle > 180)
        {
            console_.println("ERR: angle must be 0..180");
            return;
        }
        auto cal = ctx_.storage->getCalibration();
        cal.lockAngle = static_cast<uint16_t>(angle);
        ctx_.storage->saveCalibration(cal);
        ctx_.latch->setAngles(cal.lockAngle, cal.unlockAngle);
        console_.println("Saved lock_angle to NVS");
    }
    else if (sub.equalsIgnoreCase("set-unlock") && rest.length() > 0)
    {
        int angle = rest.toInt();
        if (angle < 0 || angle > 180)
        {
            console_.println("ERR: angle must be 0..180");
            return;
        }
        auto cal = ctx_.storage->getCalibration();
        cal.unlockAngle = static_cast<uint16_t>(angle);
        ctx_.storage->saveCalibration(cal);
        ctx_.latch->setAngles(cal.lockAngle, cal.unlockAngle);
        console_.println("Saved unlock_angle to NVS");
    }
    else
    {
        console_.println("Usage: servo lock|unlock|move <deg>|set-lock <deg>|set-unlock <deg>");
    }
}

void SerialCli::handlePowerCommand(const String &args)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    if (sub.equalsIgnoreCase("boost"))
    {
        if (rest == "1")
        {
            ctx_.power->enableBoostRail(true);
            console_.println("Stage 1 BOOST_RFID_EN = ON");
        }
        else if (rest == "0")
        {
            ctx_.power->disableBoostRail();
            console_.println("Stage 1 BOOST_RFID_EN = OFF");
        }
        else
        {
            console_.println("Usage: power boost <0|1>");
        }
    }
    else if (sub.equalsIgnoreCase("servo"))
    {
        if (rest == "1")
        {
            if (!ctx_.power->enableServoRail(/*autoEnableBoost=*/false, true))
            {
                console_.println("ERR: Enable Stage 1 (power boost 1) before enabling Stage 2 servo rail");
            }
            else
            {
                console_.println("Stage 2 SERVO_EN = ON");
            }
        }
        else if (rest == "0")
        {
            ctx_.power->disableServoRail();
            console_.println("Stage 2 SERVO_EN = OFF (SERVO_PWM driven LOW)");
        }
        else
        {
            console_.println("Usage: power servo <0|1>");
        }
    }
    else
    {
        console_.println("Usage: power boost <0|1> | power servo <0|1>");
    }
}

void SerialCli::handleTagsCommand(const String &args)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    if (sub.equalsIgnoreCase("list"))
    {
        uint8_t count = ctx_.storage->getTagCount();
        char header[48];
        std::snprintf(header, sizeof(header), "Authorized tags (%u/%u):",
                      static_cast<unsigned int>(count),
                      static_cast<unsigned int>(Config::MAX_AUTHORIZED_TAGS));
        console_.println(header);
        for (uint8_t i = 0; i < count; ++i)
        {
            char tag[Config::RFID_TAG_HEX_LEN + 1];
            if (ctx_.storage->getTag(i, tag, sizeof(tag)))
            {
                char line[32];
                std::snprintf(line, sizeof(line), "  [%u] %s", static_cast<unsigned int>(i), tag);
                console_.println(line);
            }
        }
    }
    else if (sub.equalsIgnoreCase("add") && rest.length() > 0)
    {
        auto res = ctx_.storage->addTag(rest.c_str());
        if (res == TagStorage::AddResult::ADDED)
            console_.println("Tag added");
        else if (res == TagStorage::AddResult::ALREADY_EXISTS)
            console_.println("Tag already enrolled");
        else if (res == TagStorage::AddResult::STORAGE_FULL)
            console_.println("ERR: tag storage full");
        else
            console_.println("ERR: invalid tag format (expected 10 hex chars)");
    }
    else if (sub.equalsIgnoreCase("remove") && rest.length() > 0)
    {
        if (ctx_.storage->removeTag(rest.c_str()))
            console_.println("Tag removed");
        else
            console_.println("Tag not found");
    }
    else if (sub.equalsIgnoreCase("wipe"))
    {
        ctx_.storage->wipeTags();
        console_.println("All authorized tags wiped");
    }
    else
    {
        console_.println("Usage: tags list | tags add <10HEX> | tags remove <10HEX> | tags wipe");
    }
}

void SerialCli::handleConfigCommand(const String &args)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    if (sub.equalsIgnoreCase("get"))
    {
        printStatus();
    }
    else if (sub.equalsIgnoreCase("reset"))
    {
        ctx_.storage->resetCalibrationToDefaults();
        const auto &cal = ctx_.storage->getCalibration();
        ctx_.latch->setAngles(cal.lockAngle, cal.unlockAngle);
        console_.println("Calibration reset to defaults");
    }
    else if (sub.equalsIgnoreCase("set"))
    {
        String key, valStr;
        splitFirstToken(rest, key, valStr);
        if (key.length() == 0 || valStr.length() == 0)
        {
            console_.println("Usage: config set <ir_thresh|grace_ms|max_unlock_ms> <val>");
            return;
        }
        int val = valStr.toInt();
        if (val <= 0)
        {
            console_.println("ERR: value must be > 0");
            return;
        }
        auto cal = ctx_.storage->getCalibration();
        if (key.equalsIgnoreCase("ir_thresh"))
        {
            cal.irThreshold = static_cast<uint16_t>(val);
        }
        else if (key.equalsIgnoreCase("grace_ms"))
        {
            cal.unlockGraceMs = static_cast<uint32_t>(val);
        }
        else if (key.equalsIgnoreCase("max_unlock_ms"))
        {
            cal.unlockMaxMs = static_cast<uint32_t>(val);
        }
        else
        {
            console_.println("ERR: unknown key (use ir_thresh, grace_ms, max_unlock_ms)");
            return;
        }
        ctx_.storage->saveCalibration(cal);
        console_.println("Config saved");
    }
    else
    {
        console_.println("Usage: config get | config set <key> <val> | config reset");
    }
}

void SerialCli::handleSleepCommand(const String &args)
{
    String sub, rest;
    splitFirstToken(args, sub, rest);
    int sec = (rest.length() > 0) ? rest.toInt() : 10;
    if (sec <= 0 || sec > 3600)
    {
        console_.println("ERR: seconds must be 1..3600");
        return;
    }

    irStreaming_ = false;
    uint32_t ms = static_cast<uint32_t>(sec) * 1000UL;
    if (sub.equalsIgnoreCase("deep"))
    {
        console_.println("Entering deep sleep (all rails OFF)...");
        ctx_.power->enterDeepSleep(ms, true);
    }
    else if (sub.equalsIgnoreCase("light"))
    {
        console_.println("Entering light sleep (all rails OFF)...");
        ctx_.power->enterLightSleep(ms, true, true);
        console_.println("Woke from light sleep");
    }
    else
    {
        console_.println("Usage: sleep deep <sec> | sleep light <sec>");
    }
}

SerialCli::Action SerialCli::processLine(const String &rawLine, unsigned long nowMs)
{
    String trimmed = rawLine;
    trimmed.trim();
    if (trimmed.length() == 0)
    {
        return Action::NONE;
    }

    lastActivityMs_ = nowMs;

    String cmd, args;
    splitFirstToken(trimmed, cmd, args);

    if (cmd.equalsIgnoreCase("exit"))
    {
        irStreaming_ = false;
        if (ctx_.power)
        {
            ctx_.power->cutAllPower();
        }
        console_.println("Exiting BENCH_DIAG -> SLEEP_POLL");
        return Action::EXIT_DIAG;
    }

    if (cmd.equalsIgnoreCase("help"))
    {
        printHelp();
    }
    else if (cmd.equalsIgnoreCase("status"))
    {
        printStatus();
    }
    else if (cmd.equalsIgnoreCase("ir"))
    {
        handleIrCommand(args);
    }
    else if (cmd.equalsIgnoreCase("rfid"))
    {
        handleRfidCommand(args, nowMs);
    }
    else if (cmd.equalsIgnoreCase("servo"))
    {
        handleServoCommand(args);
    }
    else if (cmd.equalsIgnoreCase("power"))
    {
        handlePowerCommand(args);
    }
    else if (cmd.equalsIgnoreCase("led"))
    {
        if (args.equalsIgnoreCase("test"))
        {
            ctx_.led->play(StatusLedController::Pattern::UNLOCK_OK, nowMs);
            console_.println("LED test cue triggered");
        }
        else
        {
            console_.println("Usage: led test");
        }
    }
    else if (cmd.equalsIgnoreCase("tags"))
    {
        handleTagsCommand(args);
    }
    else if (cmd.equalsIgnoreCase("config"))
    {
        handleConfigCommand(args);
    }
    else if (cmd.equalsIgnoreCase("sleep"))
    {
        handleSleepCommand(args);
    }
    else
    {
        console_.println("Unknown command. Type 'help' for commands.");
        return Action::NONE;
    }

    return Action::ENTER_DIAG;
}
