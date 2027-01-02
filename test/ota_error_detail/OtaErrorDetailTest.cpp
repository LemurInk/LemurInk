#include <gtest/gtest.h>

#include "OtaErrorDetail.h"

TEST(OtaErrorDetail, MapsSpecificFailures) {
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::HTTP_ERROR), StrId::STR_OTA_SERVER_UNREACHABLE);
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::JSON_PARSE_ERROR), StrId::STR_OTA_MANIFEST_INVALID);
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::OOM_ERROR), StrId::STR_MEMORY_ERROR);
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::WRONG_DEVICE_ERROR), StrId::STR_FIRMWARE_WRONG_DEVICE);
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::INTEGRITY_ERROR), StrId::STR_INVALID_FIRMWARE);
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::INTERNAL_UPDATE_ERROR), StrId::STR_FIRMWARE_WRITE_FAILED);
}

TEST(OtaErrorDetail, HasFallbackForOtherCodes) {
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::OK), StrId::STR_ERROR_GENERAL_FAILURE);
  EXPECT_EQ(otaErrorDetailId(OtaUpdater::NO_UPDATE), StrId::STR_ERROR_GENERAL_FAILURE);
}
