#pragma once
#include <Arduino.h>
#include <cstddef>
#include <cstdint>
#include "config/Config.h"

class RfidController
{
public:
    struct ReadResult
    {
        bool valid = false;
        bool checksumError = false;
        char tagId[Config::RFID_TAG_HEX_LEN + 1] = {0};
        uint8_t rawFrame[Config::RFID_FRAME_LEN] = {0};
        size_t rawLen = 0;
    };

    explicit RfidController(HardwareSerial &uart);

    void begin();
    void flush();
    void resetParser();

    // Streaming parser for Grove 125 kHz EM4100/EM4200 14-byte UART frames:
    // [0x02 STX][10 ASCII hex tag chars][2 ASCII hex XOR checksum][0x03 ETX]
    bool feedByte(uint8_t byte, ReadResult &outResult);

    // Drains available UART bytes until a valid frame is decoded (or buffer empties).
    // Returns true if a valid tag frame was decoded; sets outResult.checksumError if
    // a complete frame failed checksum verification during the poll.
    bool poll(ReadResult &outResult);

    static bool isValidTagId(const char *tagId);
    static uint8_t computeXorChecksum(const uint8_t data[5]);
    static bool validateFrame(const uint8_t *frame, size_t len, char *outTagId, bool *outChecksumError = nullptr);

private:
    static int hexCharToNibble(uint8_t c);

    HardwareSerial &uart_;
    uint8_t frameBuf_[Config::RFID_FRAME_LEN] = {0};
    size_t frameIndex_ = 0;
    bool inFrame_ = false;
};
