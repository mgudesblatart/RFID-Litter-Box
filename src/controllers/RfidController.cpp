#include "RfidController.h"
#include "config/Pins.h"
#include <cctype>
#include <cstring>

RfidController::RfidController(HardwareSerial &uart) : uart_(uart) {}

void RfidController::begin()
{
    uart_.begin(Config::RFID_BAUD_RATE, SERIAL_8N1, Pins::RFID_RX, Pins::RFID_TX);
    resetParser();
}

void RfidController::flush()
{
    while (uart_.available() > 0)
    {
        (void)uart_.read();
    }
    resetParser();
}

void RfidController::resetParser()
{
    frameIndex_ = 0;
    inFrame_ = false;
    std::memset(frameBuf_, 0, sizeof(frameBuf_));
}

int RfidController::hexCharToNibble(uint8_t c)
{
    if (c >= '0' && c <= '9')
    {
        return static_cast<int>(c - '0');
    }
    if (c >= 'A' && c <= 'F')
    {
        return static_cast<int>(c - 'A' + 10);
    }
    if (c >= 'a' && c <= 'f')
    {
        return static_cast<int>(c - 'a' + 10);
    }
    return -1;
}

bool RfidController::isValidTagId(const char *tagId)
{
    if (!tagId || std::strlen(tagId) != Config::RFID_TAG_HEX_LEN)
    {
        return false;
    }
    for (size_t i = 0; i < Config::RFID_TAG_HEX_LEN; ++i)
    {
        if (hexCharToNibble(static_cast<uint8_t>(tagId[i])) < 0)
        {
            return false;
        }
    }
    return true;
}

uint8_t RfidController::computeXorChecksum(const uint8_t data[5])
{
    return static_cast<uint8_t>(data[0] ^ data[1] ^ data[2] ^ data[3] ^ data[4]);
}

bool RfidController::validateFrame(const uint8_t *frame, size_t len, char *outTagId, bool *outChecksumError)
{
    if (outChecksumError)
    {
        *outChecksumError = false;
    }
    if (!frame || len != Config::RFID_FRAME_LEN)
    {
        return false;
    }
    if (frame[0] != Config::RFID_STX || frame[Config::RFID_FRAME_LEN - 1] != Config::RFID_ETX)
    {
        return false;
    }

    uint8_t dataBytes[5] = {0};
    for (size_t i = 0; i < 5; ++i)
    {
        int hi = hexCharToNibble(frame[1 + i * 2]);
        int lo = hexCharToNibble(frame[2 + i * 2]);
        if (hi < 0 || lo < 0)
        {
            return false;
        }
        dataBytes[i] = static_cast<uint8_t>((hi << 4) | lo);
    }

    int chkHi = hexCharToNibble(frame[11]);
    int chkLo = hexCharToNibble(frame[12]);
    if (chkHi < 0 || chkLo < 0)
    {
        return false;
    }
    uint8_t expectedChecksum = static_cast<uint8_t>((chkHi << 4) | chkLo);
    uint8_t actualChecksum = computeXorChecksum(dataBytes);
    if (expectedChecksum != actualChecksum)
    {
        if (outChecksumError)
        {
            *outChecksumError = true;
        }
        return false;
    }

    if (outTagId)
    {
        for (size_t i = 0; i < Config::RFID_TAG_HEX_LEN; ++i)
        {
            outTagId[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(frame[1 + i])));
        }
        outTagId[Config::RFID_TAG_HEX_LEN] = '\0';
    }
    return true;
}

bool RfidController::feedByte(uint8_t byte, ReadResult &outResult)
{
    outResult.valid = false;
    outResult.checksumError = false;

    if (byte == Config::RFID_STX)
    {
        // Start (or restart) frame cleanly on STX
        inFrame_ = true;
        frameIndex_ = 0;
        frameBuf_[frameIndex_++] = byte;
        return false;
    }

    if (!inFrame_)
    {
        return false;
    }

    // Bytes 1..12 must be ASCII hex; byte 13 must be ETX
    if (frameIndex_ < Config::RFID_FRAME_LEN - 1)
    {
        if (hexCharToNibble(byte) < 0)
        {
            resetParser();
            return false;
        }
        frameBuf_[frameIndex_++] = byte;
        return false;
    }

    // Expecting ETX at final index (13)
    if (byte != Config::RFID_ETX)
    {
        resetParser();
        return false;
    }

    frameBuf_[frameIndex_++] = byte;

    bool checksumErr = false;
    char parsedId[Config::RFID_TAG_HEX_LEN + 1] = {0};
    bool ok = validateFrame(frameBuf_, frameIndex_, parsedId, &checksumErr);

    std::memcpy(outResult.rawFrame, frameBuf_, frameIndex_);
    outResult.rawLen = frameIndex_;
    outResult.checksumError = checksumErr;

    resetParser();

    if (ok)
    {
        std::memcpy(outResult.tagId, parsedId, sizeof(parsedId));
        outResult.valid = true;
        return true;
    }
    return false;
}

bool RfidController::poll(ReadResult &outResult)
{
    outResult = ReadResult{};
    bool sawChecksumError = false;

    while (uart_.available() > 0)
    {
        int raw = uart_.read();
        if (raw < 0)
        {
            break;
        }
        ReadResult step{};
        if (feedByte(static_cast<uint8_t>(raw), step))
        {
            outResult = step;
            return true;
        }
        if (step.checksumError)
        {
            sawChecksumError = true;
            outResult.checksumError = true;
            std::memcpy(outResult.rawFrame, step.rawFrame, step.rawLen);
            outResult.rawLen = step.rawLen;
        }
    }

    outResult.checksumError = sawChecksumError;
    return false;
}
