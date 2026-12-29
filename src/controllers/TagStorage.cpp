#include "TagStorage.h"
#include "controllers/RfidController.h"
#include <Preferences.h>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace
{
    constexpr const char *KEY_SCHEMA_VER = "schema_ver";
    constexpr const char *KEY_TAG_COUNT = "tag_count";
    constexpr const char *KEY_LOCK_ANGLE = "lock_angle";
    constexpr const char *KEY_UNLOCK_ANGLE = "unlock_angle";
    constexpr const char *KEY_IR_THRESH = "ir_thresh";
    constexpr const char *KEY_GRACE_MS = "grace_ms";
    constexpr const char *KEY_MAX_UNLOCK_MS = "max_unlock_ms";

    void makeTagKey(uint8_t index, char *outKey, size_t bufLen)
    {
        snprintf(outKey, bufLen, "tag_%u", static_cast<unsigned int>(index));
    }
} // namespace

bool TagStorage::normalizeTagId(const char *input, char outNormalized[Config::RFID_TAG_HEX_LEN + 1])
{
    if (!RfidController::isValidTagId(input))
    {
        return false;
    }
    for (size_t i = 0; i < Config::RFID_TAG_HEX_LEN; ++i)
    {
        outNormalized[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(input[i])));
    }
    outNormalized[Config::RFID_TAG_HEX_LEN] = '\0';
    return true;
}

bool TagStorage::begin()
{
    tagCount_ = 0;
    std::memset(tags_, 0, sizeof(tags_));
    calibration_ = CalibrationConfig{};

    Preferences prefs;
    if (!prefs.begin(Config::NVS_NAMESPACE, false))
    {
        return false;
    }

    uint8_t schemaVer = prefs.getUChar(KEY_SCHEMA_VER, 0);
    if (schemaVer != Config::NVS_SCHEMA_VERSION)
    {
        prefs.clear();
        prefs.putUChar(KEY_SCHEMA_VER, Config::NVS_SCHEMA_VERSION);
        prefs.putUChar(KEY_TAG_COUNT, 0);
        prefs.putUShort(KEY_LOCK_ANGLE, calibration_.lockAngle);
        prefs.putUShort(KEY_UNLOCK_ANGLE, calibration_.unlockAngle);
        prefs.putUShort(KEY_IR_THRESH, calibration_.irThreshold);
        prefs.putUInt(KEY_GRACE_MS, calibration_.unlockGraceMs);
        prefs.putUInt(KEY_MAX_UNLOCK_MS, calibration_.unlockMaxMs);
        prefs.end();
        return true;
    }

    uint8_t storedCount = prefs.getUChar(KEY_TAG_COUNT, 0);
    if (storedCount > Config::MAX_AUTHORIZED_TAGS)
    {
        storedCount = Config::MAX_AUTHORIZED_TAGS;
    }

    for (uint8_t i = 0; i < storedCount; ++i)
    {
        char key[16];
        makeTagKey(i, key, sizeof(key));
        String value = prefs.getString(key, "");
        char normalized[Config::RFID_TAG_HEX_LEN + 1];
        if (normalizeTagId(value.c_str(), normalized))
        {
            std::memcpy(tags_[tagCount_], normalized, sizeof(normalized));
            ++tagCount_;
        }
    }

    calibration_.lockAngle = prefs.getUShort(KEY_LOCK_ANGLE, Config::DEFAULT_LOCK_ANGLE);
    calibration_.unlockAngle = prefs.getUShort(KEY_UNLOCK_ANGLE, Config::DEFAULT_UNLOCK_ANGLE);
    calibration_.irThreshold = prefs.getUShort(KEY_IR_THRESH, Config::DEFAULT_IR_THRESHOLD);
    calibration_.unlockGraceMs = prefs.getUInt(KEY_GRACE_MS, Config::DEFAULT_UNLOCK_GRACE_MS);
    calibration_.unlockMaxMs = prefs.getUInt(KEY_MAX_UNLOCK_MS, Config::DEFAULT_UNLOCK_MAX_MS);

    if (calibration_.lockAngle > Config::SERVO_MAX_ANGLE)
    {
        calibration_.lockAngle = Config::DEFAULT_LOCK_ANGLE;
    }
    if (calibration_.unlockAngle > Config::SERVO_MAX_ANGLE)
    {
        calibration_.unlockAngle = Config::DEFAULT_UNLOCK_ANGLE;
    }
    if (calibration_.unlockMaxMs < calibration_.unlockGraceMs)
    {
        calibration_.unlockMaxMs = calibration_.unlockGraceMs;
    }

    prefs.end();
    return true;
}

bool TagStorage::persistTags()
{
    Preferences prefs;
    if (!prefs.begin(Config::NVS_NAMESPACE, false))
    {
        return false;
    }
    prefs.putUChar(KEY_SCHEMA_VER, Config::NVS_SCHEMA_VERSION);
    prefs.putUChar(KEY_TAG_COUNT, tagCount_);
    for (uint8_t i = 0; i < Config::MAX_AUTHORIZED_TAGS; ++i)
    {
        char key[16];
        makeTagKey(i, key, sizeof(key));
        if (i < tagCount_)
        {
            prefs.putString(key, tags_[i]);
        }
        else if (prefs.isKey(key))
        {
            prefs.remove(key);
        }
    }
    prefs.end();
    return true;
}

bool TagStorage::persistCalibration()
{
    Preferences prefs;
    if (!prefs.begin(Config::NVS_NAMESPACE, false))
    {
        return false;
    }
    prefs.putUChar(KEY_SCHEMA_VER, Config::NVS_SCHEMA_VERSION);
    prefs.putUShort(KEY_LOCK_ANGLE, calibration_.lockAngle);
    prefs.putUShort(KEY_UNLOCK_ANGLE, calibration_.unlockAngle);
    prefs.putUShort(KEY_IR_THRESH, calibration_.irThreshold);
    prefs.putUInt(KEY_GRACE_MS, calibration_.unlockGraceMs);
    prefs.putUInt(KEY_MAX_UNLOCK_MS, calibration_.unlockMaxMs);
    prefs.end();
    return true;
}

TagStorage::AddResult TagStorage::addTag(const char *tagId)
{
    char normalized[Config::RFID_TAG_HEX_LEN + 1];
    if (!normalizeTagId(tagId, normalized))
    {
        return AddResult::INVALID_FORMAT;
    }

    if (isAuthorized(normalized))
    {
        return AddResult::ALREADY_EXISTS;
    }

    if (tagCount_ >= Config::MAX_AUTHORIZED_TAGS)
    {
        return AddResult::STORAGE_FULL;
    }

    std::memcpy(tags_[tagCount_], normalized, sizeof(normalized));
    ++tagCount_;
    persistTags();
    return AddResult::ADDED;
}

bool TagStorage::removeTag(const char *tagId)
{
    char normalized[Config::RFID_TAG_HEX_LEN + 1];
    if (!normalizeTagId(tagId, normalized))
    {
        return false;
    }

    for (uint8_t i = 0; i < tagCount_; ++i)
    {
        if (std::strcmp(tags_[i], normalized) == 0)
        {
            for (uint8_t j = i; j + 1 < tagCount_; ++j)
            {
                std::memcpy(tags_[j], tags_[j + 1], sizeof(tags_[j]));
            }
            --tagCount_;
            std::memset(tags_[tagCount_], 0, sizeof(tags_[tagCount_]));
            persistTags();
            return true;
        }
    }
    return false;
}

void TagStorage::wipeTags()
{
    tagCount_ = 0;
    std::memset(tags_, 0, sizeof(tags_));
    persistTags();
}

bool TagStorage::isAuthorized(const char *tagId) const
{
    char normalized[Config::RFID_TAG_HEX_LEN + 1];
    if (!normalizeTagId(tagId, normalized))
    {
        return false;
    }

    for (uint8_t i = 0; i < tagCount_; ++i)
    {
        if (std::strcmp(tags_[i], normalized) == 0)
        {
            return true;
        }
    }
    return false;
}

bool TagStorage::getTag(uint8_t index, char *outBuf, size_t bufLen) const
{
    if (index >= tagCount_ || !outBuf || bufLen < (Config::RFID_TAG_HEX_LEN + 1))
    {
        return false;
    }
    std::memcpy(outBuf, tags_[index], Config::RFID_TAG_HEX_LEN + 1);
    return true;
}

bool TagStorage::saveCalibration(const CalibrationConfig &cfg)
{
    CalibrationConfig validated = cfg;
    if (validated.lockAngle > Config::SERVO_MAX_ANGLE)
    {
        validated.lockAngle = Config::SERVO_MAX_ANGLE;
    }
    if (validated.unlockAngle > Config::SERVO_MAX_ANGLE)
    {
        validated.unlockAngle = Config::SERVO_MAX_ANGLE;
    }
    if (validated.unlockMaxMs < validated.unlockGraceMs)
    {
        validated.unlockMaxMs = validated.unlockGraceMs;
    }
    calibration_ = validated;
    return persistCalibration();
}

void TagStorage::resetCalibrationToDefaults()
{
    calibration_ = CalibrationConfig{};
    persistCalibration();
}
