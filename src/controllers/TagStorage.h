#pragma once
#include <Arduino.h>
#include <cstddef>
#include <cstdint>
#include "config/Config.h"

class TagStorage
{
public:
    struct CalibrationConfig
    {
        uint16_t lockAngle = Config::DEFAULT_LOCK_ANGLE;
        uint16_t unlockAngle = Config::DEFAULT_UNLOCK_ANGLE;
        uint16_t irThreshold = Config::DEFAULT_IR_THRESHOLD;
        uint32_t unlockGraceMs = Config::DEFAULT_UNLOCK_GRACE_MS;
        uint32_t unlockMaxMs = Config::DEFAULT_UNLOCK_MAX_MS;
    };

    enum class AddResult : uint8_t
    {
        ADDED = 0,
        ALREADY_EXISTS,
        STORAGE_FULL,
        INVALID_FORMAT
    };

    bool begin();

    AddResult addTag(const char *tagId);
    bool removeTag(const char *tagId);
    void wipeTags();

    bool isAuthorized(const char *tagId) const;
    uint8_t getTagCount() const { return tagCount_; }
    bool getTag(uint8_t index, char *outBuf, size_t bufLen) const;

    const CalibrationConfig &getCalibration() const { return calibration_; }
    bool saveCalibration(const CalibrationConfig &cfg);
    void resetCalibrationToDefaults();

private:
    static bool normalizeTagId(const char *input, char outNormalized[Config::RFID_TAG_HEX_LEN + 1]);
    bool persistTags();
    bool persistCalibration();

    char tags_[Config::MAX_AUTHORIZED_TAGS][Config::RFID_TAG_HEX_LEN + 1] = {};
    uint8_t tagCount_ = 0;
    CalibrationConfig calibration_{};
};
