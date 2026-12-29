#include <unity.h>
#include <cstdio>
#include "test_helpers.h"
#include "config/Config.h"
#include "controllers/TagStorage.h"

void test_TagStorage_enrolls_deduplicates_caps_at_8_and_persists(void)
{
    TagStorage storage;
    TEST_ASSERT_TRUE(storage.begin());
    TEST_ASSERT_EQUAL_UINT8(0, storage.getTagCount());

    // Invalid formats rejected
    TEST_ASSERT_EQUAL_INT(static_cast<int>(TagStorage::AddResult::INVALID_FORMAT),
                          static_cast<int>(storage.addTag("1234")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(TagStorage::AddResult::INVALID_FORMAT),
                          static_cast<int>(storage.addTag("0A1B2C3D4G")));

    // Add + lowercase normalization + duplicate detection
    TEST_ASSERT_EQUAL_INT(static_cast<int>(TagStorage::AddResult::ADDED),
                          static_cast<int>(storage.addTag("0a1b2c3d4e")));
    TEST_ASSERT_TRUE(storage.isAuthorized("0A1B2C3D4E"));
    TEST_ASSERT_TRUE(storage.isAuthorized("0a1b2c3d4e"));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(TagStorage::AddResult::ALREADY_EXISTS),
                          static_cast<int>(storage.addTag("0A1B2C3D4E")));

    // Fill remaining 7 slots up to MAX_AUTHORIZED_TAGS (8)
    for (int i = 1; i < Config::MAX_AUTHORIZED_TAGS; ++i)
    {
        char tag[11];
        std::snprintf(tag, sizeof(tag), "AA0000000%X", i);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(TagStorage::AddResult::ADDED),
                              static_cast<int>(storage.addTag(tag)));
    }
    TEST_ASSERT_EQUAL_UINT8(8, storage.getTagCount());

    // 9th unique tag must be rejected as STORAGE_FULL
    TEST_ASSERT_EQUAL_INT(static_cast<int>(TagStorage::AddResult::STORAGE_FULL),
                          static_cast<int>(storage.addTag("FFFFFFFFFF")));

    // Reload into a fresh instance to verify NVS persistence
    TagStorage reloaded;
    TEST_ASSERT_TRUE(reloaded.begin());
    TEST_ASSERT_EQUAL_UINT8(8, reloaded.getTagCount());
    TEST_ASSERT_TRUE(reloaded.isAuthorized("0A1B2C3D4E"));
    TEST_ASSERT_TRUE(reloaded.isAuthorized("AA00000007"));
}

void test_TagStorage_remove_and_wipe_preserve_calibration(void)
{
    TagStorage storage;
    storage.begin();
    storage.addTag("1111111111");
    storage.addTag("2222222222");
    storage.addTag("3333333333");

    TagStorage::CalibrationConfig cal = storage.getCalibration();
    cal.irThreshold = 320;
    cal.unlockAngle = 105;
    TEST_ASSERT_TRUE(storage.saveCalibration(cal));

    TEST_ASSERT_TRUE(storage.removeTag("2222222222"));
    TEST_ASSERT_EQUAL_UINT8(2, storage.getTagCount());
    TEST_ASSERT_FALSE(storage.isAuthorized("2222222222"));
    TEST_ASSERT_TRUE(storage.isAuthorized("3333333333"));

    storage.wipeTags();
    TEST_ASSERT_EQUAL_UINT8(0, storage.getTagCount());

    TagStorage reloaded;
    reloaded.begin();
    TEST_ASSERT_EQUAL_UINT8(0, reloaded.getTagCount());
    TEST_ASSERT_EQUAL_UINT16(320, reloaded.getCalibration().irThreshold);
    TEST_ASSERT_EQUAL_UINT16(105, reloaded.getCalibration().unlockAngle);
}

void test_TagStorage_calibration_clamps_persists_and_resets(void)
{
    TagStorage storage;
    storage.begin();

    TagStorage::CalibrationConfig cal{};
    cal.lockAngle = 250;     // clamped to 180
    cal.unlockAngle = 190;   // clamped to 180
    cal.irThreshold = 275;
    cal.unlockGraceMs = 9000;
    cal.unlockMaxMs = 5000;  // clamped up to graceMs (9000)

    TEST_ASSERT_TRUE(storage.saveCalibration(cal));
    TEST_ASSERT_EQUAL_UINT16(180, storage.getCalibration().lockAngle);
    TEST_ASSERT_EQUAL_UINT16(180, storage.getCalibration().unlockAngle);
    TEST_ASSERT_EQUAL_UINT32(9000, storage.getCalibration().unlockMaxMs);

    storage.resetCalibrationToDefaults();
    TEST_ASSERT_EQUAL_UINT16(Config::DEFAULT_LOCK_ANGLE, storage.getCalibration().lockAngle);
    TEST_ASSERT_EQUAL_UINT16(Config::DEFAULT_UNLOCK_ANGLE, storage.getCalibration().unlockAngle);
    TEST_ASSERT_EQUAL_UINT16(Config::DEFAULT_IR_THRESHOLD, storage.getCalibration().irThreshold);
}
