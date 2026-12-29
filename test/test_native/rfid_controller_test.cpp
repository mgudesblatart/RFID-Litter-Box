#include <unity.h>
#include <cstdio>
#include <cstring>
#include "test_helpers.h"
#include "config/Config.h"
#include "config/Pins.h"
#include "controllers/RfidController.h"

namespace
{
    void buildEm4100Frame(const char *tagHex10, uint8_t outFrame[14], uint8_t checksumXorMask = 0)
    {
        uint8_t bytes[5] = {0};
        for (int i = 0; i < 5; ++i)
        {
            unsigned int val = 0;
            std::sscanf(tagHex10 + (i * 2), "%2x", &val);
            bytes[i] = static_cast<uint8_t>(val);
        }
        uint8_t chk = static_cast<uint8_t>(RfidController::computeXorChecksum(bytes) ^ checksumXorMask);
        outFrame[0] = Config::RFID_STX;
        std::memcpy(outFrame + 1, tagHex10, 10);
        char chkBuf[3];
        std::snprintf(chkBuf, sizeof(chkBuf), "%02X", chk);
        outFrame[11] = static_cast<uint8_t>(chkBuf[0]);
        outFrame[12] = static_cast<uint8_t>(chkBuf[1]);
        outFrame[13] = Config::RFID_ETX;
    }
} // namespace

void test_Rfid_parses_valid_em4100_frame_and_normalizes_uppercase(void)
{
    HardwareSerial uart(1);
    RfidController rfid(uart);
    rfid.begin();

    TEST_ASSERT_TRUE(uart.isBegun());
    TEST_ASSERT_EQUAL_UINT32(Config::RFID_BAUD_RATE, uart.getBaudRate());
    TEST_ASSERT_EQUAL_INT(Pins::RFID_RX, uart.getRxPin());
    TEST_ASSERT_EQUAL_INT(Pins::RFID_TX, uart.getTxPin());

    uint8_t frame[14];
    buildEm4100Frame("0a1b2c3d4e", frame);
    uart.injectRxBytes(frame, sizeof(frame));

    RfidController::ReadResult res{};
    TEST_ASSERT_TRUE(rfid.poll(res));
    TEST_ASSERT_TRUE(res.valid);
    TEST_ASSERT_FALSE(res.checksumError);
    TEST_ASSERT_EQUAL_STRING("0A1B2C3D4E", res.tagId);
}

void test_Rfid_rejects_bad_checksum_and_sets_checksum_error(void)
{
    HardwareSerial uart(1);
    RfidController rfid(uart);
    rfid.begin();

    uint8_t badFrame[14];
    buildEm4100Frame("123456789A", badFrame, /*checksumXorMask=*/0xFF);
    uart.injectRxBytes(badFrame, sizeof(badFrame));

    RfidController::ReadResult res{};
    TEST_ASSERT_FALSE(rfid.poll(res));
    TEST_ASSERT_FALSE(res.valid);
    TEST_ASSERT_TRUE(res.checksumError);
}

void test_Rfid_recovers_from_garbage_prefix_and_nested_stx(void)
{
    HardwareSerial uart(1);
    RfidController rfid(uart);
    rfid.begin();

    // Garbage bytes + partial truncated frame + valid frame
    const uint8_t noise[] = {0xFF, 'X', 'Y', Config::RFID_STX, '0', '1', 'A'};
    uart.injectRxBytes(noise, sizeof(noise));

    uint8_t goodFrame[14];
    buildEm4100Frame("DEADBEEF01", goodFrame);
    uart.injectRxBytes(goodFrame, sizeof(goodFrame));

    RfidController::ReadResult res{};
    TEST_ASSERT_TRUE(rfid.poll(res));
    TEST_ASSERT_EQUAL_STRING("DEADBEEF01", res.tagId);
}

void test_Rfid_rejects_non_hex_and_bad_etx(void)
{
    HardwareSerial uart(1);
    RfidController rfid(uart);
    rfid.begin();

    uint8_t badHex[14];
    buildEm4100Frame("0A1B2C3D4E", badHex);
    badHex[5] = 'G'; // invalid hex
    uart.injectRxBytes(badHex, sizeof(badHex));

    uint8_t badEtx[14];
    buildEm4100Frame("0A1B2C3D4E", badEtx);
    badEtx[13] = 0x04; // wrong ETX
    uart.injectRxBytes(badEtx, sizeof(badEtx));

    RfidController::ReadResult res{};
    TEST_ASSERT_FALSE(rfid.poll(res));
    TEST_ASSERT_FALSE(res.valid);
    TEST_ASSERT_FALSE(res.checksumError);
}

void test_Rfid_flush_clears_stale_uart_bytes(void)
{
    HardwareSerial uart(1);
    RfidController rfid(uart);
    rfid.begin();

    uint8_t frame[14];
    buildEm4100Frame("0102030405", frame);
    uart.injectRxBytes(frame, sizeof(frame));
    rfid.flush();

    RfidController::ReadResult res{};
    TEST_ASSERT_FALSE(rfid.poll(res));
}
