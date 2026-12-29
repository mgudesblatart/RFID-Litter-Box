#include <unity.h>
#include <cstdio>
#include <cstring>
#include "test_helpers.h"
#include "config/Config.h"
#include "config/Pins.h"
#include "controllers/IrSensorController.h"
#include "controllers/LatchServoController.h"
#include "controllers/PowerController.h"
#include "controllers/RfidController.h"
#include "controllers/SerialCli.h"
#include "controllers/StatusLedController.h"
#include "controllers/TagStorage.h"

namespace
{
    struct CliFixture
    {
        HardwareSerial rfidUart{1};
        HardwareSerial console{0};
        PowerController power;
        IrSensorController ir;
        RfidController rfid{rfidUart};
        LatchServoController latch{power};
        StatusLedController led;
        TagStorage storage;
        SerialCli cli{console};

        static const char *fakeState(void *) { return "DIAG"; }

        void init()
        {
            power.begin();
            ir.begin();
            rfid.begin();
            led.begin();
            storage.begin();
            latch.begin(storage.getCalibration().lockAngle, storage.getCalibration().unlockAngle);

            SerialCli::Context ctx{};
            ctx.power = &power;
            ctx.ir = &ir;
            ctx.rfid = &rfid;
            ctx.latch = &latch;
            ctx.led = &led;
            ctx.storage = &storage;
            ctx.getStateName = &CliFixture::fakeState;
            ctx.userData = this;
            cli.begin(ctx);
        }
    };

    void makeFrame(const char *tagHex10, uint8_t out[14])
    {
        uint8_t bytes[5] = {0};
        for (int i = 0; i < 5; ++i)
        {
            unsigned int v = 0;
            std::sscanf(tagHex10 + i * 2, "%2x", &v);
            bytes[i] = static_cast<uint8_t>(v);
        }
        uint8_t chk = RfidController::computeXorChecksum(bytes);
        out[0] = Config::RFID_STX;
        std::memcpy(out + 1, tagHex10, 10);
        char c[3];
        std::snprintf(c, sizeof(c), "%02X", chk);
        out[11] = static_cast<uint8_t>(c[0]);
        out[12] = static_cast<uint8_t>(c[1]);
        out[13] = Config::RFID_ETX;
    }
} // namespace

void test_SerialCli_help_status_and_exit_actions(void)
{
    CliFixture f;
    f.init();

    TEST_ASSERT_EQUAL_INT(static_cast<int>(SerialCli::Action::ENTER_DIAG),
                          static_cast<int>(f.cli.processLine("status", 100)));
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("STATE=DIAG") != std::string::npos);

    f.console.clearTx();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SerialCli::Action::EXIT_DIAG),
                          static_cast<int>(f.cli.processLine("exit", 200)));
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("SLEEP_POLL") != std::string::npos);
}

void test_SerialCli_ir_sample_and_streaming(void)
{
    CliFixture f;
    f.init();
    MockHardware::setIrAdcModel(Pins::IR_ADC, Pins::IR_LED_DRV, 3700, 3300);

    f.cli.processLine("ir sample", 100);
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("delta=400") != std::string::npos);
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("triggered=YES") != std::string::npos);

    f.console.clearTx();
    f.cli.processLine("ir stream on", 200);
    TEST_ASSERT_TRUE(f.cli.isIrStreaming());
    f.cli.tick(250);
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("IR ambient=3700") != std::string::npos);

    f.cli.processLine("ir stream off", 300);
    TEST_ASSERT_FALSE(f.cli.isIrStreaming());
}

void test_SerialCli_power_enforces_stage1_before_stage2(void)
{
    CliFixture f;
    f.init();

    // Must refuse servo rail when boost is off
    f.cli.processLine("power servo 1", 100);
    TEST_ASSERT_FALSE(f.power.isServoEnabled());
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("ERR:") != std::string::npos);

    f.cli.processLine("power boost 1", 200);
    TEST_ASSERT_TRUE(f.power.isBoostEnabled());

    f.cli.processLine("power servo 1", 300);
    TEST_ASSERT_TRUE(f.power.isServoEnabled());

    f.cli.processLine("power servo 0", 400);
    TEST_ASSERT_FALSE(f.power.isServoEnabled());
    TEST_ASSERT_EQUAL_INT(LOW, MockHardware::getPinValue(Pins::SERVO_PWM));
}

void test_SerialCli_servo_and_config_persist_to_nvs(void)
{
    CliFixture f;
    f.init();

    f.cli.processLine("servo set-lock 12", 100);
    f.cli.processLine("servo set-unlock 108", 200);
    f.cli.processLine("config set ir_thresh 280", 300);
    f.cli.processLine("servo unlock", 400);

    TEST_ASSERT_EQUAL_UINT16(12, f.storage.getCalibration().lockAngle);
    TEST_ASSERT_EQUAL_UINT16(108, f.storage.getCalibration().unlockAngle);
    TEST_ASSERT_EQUAL_UINT16(280, f.storage.getCalibration().irThreshold);
    TEST_ASSERT_EQUAL_UINT16(108, f.latch.getLastAngle());

    f.cli.processLine("config reset", 500);
    TEST_ASSERT_EQUAL_UINT16(Config::DEFAULT_LOCK_ANGLE, f.storage.getCalibration().lockAngle);
    TEST_ASSERT_EQUAL_UINT16(Config::DEFAULT_IR_THRESHOLD, f.storage.getCalibration().irThreshold);
}

void test_SerialCli_tags_and_rfid_scan_commands(void)
{
    CliFixture f;
    f.init();

    f.cli.processLine("tags add 0A1B2C3D4E", 100);
    TEST_ASSERT_TRUE(f.storage.isAuthorized("0A1B2C3D4E"));

    uint8_t frame[14];
    makeFrame("0A1B2C3D4E", frame);
    f.rfidUart.injectRxBytes(frame, sizeof(frame));

    f.console.clearTx();
    f.cli.processLine("rfid scan 200", 200);
    TEST_ASSERT_TRUE(f.console.getTxOutput().find("RFID VALID tag=0A1B2C3D4E authorized=YES") != std::string::npos);
    TEST_ASSERT_FALSE(f.power.isBoostEnabled());

    f.cli.processLine("tags wipe", 500);
    TEST_ASSERT_EQUAL_UINT8(0, f.storage.getTagCount());
}

void test_SerialCli_sleep_commands_cut_rails_and_invoke_sleep(void)
{
    CliFixture f;
    f.init();

    f.cli.processLine("power boost 1", 100);
    f.cli.processLine("sleep deep 30", 200);

    TEST_ASSERT_FALSE(f.power.isBoostEnabled());
    TEST_ASSERT_EQUAL_INT(1, MockSleep::state().deepSleepCount);
    TEST_ASSERT_EQUAL_UINT64(30000000ULL, MockSleep::state().timerWakeupUs);
}
