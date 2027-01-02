#pragma once

#if !defined(POCKETINK_PUBLIC_RELEASE) && !defined(POCKETINK_OTA_ENABLED) && defined(FREEINK_DEVICE_EEGO_A4) && \
    FREEINK_DEVICE_EEGO_A4 && !defined(SIMULATOR) && __has_include("OtaPrivateConfig.local.h")
#define POCKETINK_OTA_ENABLED 1
#endif
#ifndef POCKETINK_OTA_ENABLED
#define POCKETINK_OTA_ENABLED 0
#endif

#if !defined(POCKETINK_PUBLIC_RELEASE) && __has_include("OtaPrivateConfig.local.h")
#include "OtaPrivateConfig.local.h"
#endif

#ifndef POCKETINK_OTA_MANIFEST_URL
#define POCKETINK_OTA_MANIFEST_URL "https://github.com/LemurInk/LemurInk/releases/latest/download/ota.json"
#endif
#ifndef POCKETINK_OTA_CONFIRM_DELAY_MS
#define POCKETINK_OTA_CONFIRM_DELAY_MS 0
#endif
