#pragma once

#include <I18nKeys.h>

#include "OtaUpdater.h"

inline StrId otaErrorDetailId(const OtaUpdater::OtaUpdaterError error) {
  switch (error) {
    case OtaUpdater::HTTP_ERROR:
      return StrId::STR_OTA_SERVER_UNREACHABLE;
    case OtaUpdater::JSON_PARSE_ERROR:
      return StrId::STR_OTA_MANIFEST_INVALID;
    case OtaUpdater::OOM_ERROR:
      return StrId::STR_MEMORY_ERROR;
    case OtaUpdater::WRONG_DEVICE_ERROR:
      return StrId::STR_FIRMWARE_WRONG_DEVICE;
    case OtaUpdater::INTEGRITY_ERROR:
      return StrId::STR_INVALID_FIRMWARE;
    case OtaUpdater::INTERNAL_UPDATE_ERROR:
      return StrId::STR_FIRMWARE_WRITE_FAILED;
    default:
      return StrId::STR_ERROR_GENERAL_FAILURE;
  }
}
