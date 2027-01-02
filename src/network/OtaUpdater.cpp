#include "OtaUpdater.h"

#include "OtaConfig.h"

#if POCKETINK_OTA_ENABLED

// clang-format off
// HttpDownloader.h pulls Arduino/SdFat, whose macros collide with lwip's
// ip4_addr.h unless seen first. Pin this order; clang-format would otherwise sort
// the local header last and break the build.
#include "HttpDownloader.h"
#include <HalMemory.h>
#include <Logging.h>
#include <Memory.h>
#include <OtaManifestParser.h>
#include <SecureHttpClient.h>
#include <esp_ota_ops.h>
// clang-format on

#if __has_include(<mbedtls/sha256.h>)
#include <mbedtls/sha256.h>
#else
#define MBEDTLS_DECLARE_PRIVATE_IDENTIFIERS
#include <mbedtls/private/sha256.h>
#endif

#include <algorithm>
#include <cstring>
#include <string>

#include "FirmwareBoardTag.h"
#include "FirmwareFlasher.h"
#include "OtaVersion.h"

namespace {

constexpr char TABLE_SHA256[] = "bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce";
constexpr char SELECTOR_SHA256[] = "f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0";
constexpr uint32_t APP_OFFSET = 0x10000;
constexpr uint32_t APP_CAPACITY = 0x640000;
constexpr size_t MAX_MANIFEST_SIZE = 128 * 1024;

// Public GitHub currently chains through Let's Encrypt. Keep both ISRG roots:
// github.com uses ECDSA and the release CDN may use an RSA chain.
// Sources: https://letsencrypt.org/certs/isrgrootx1.pem and isrg-root-x2.pem.
const char PUBLIC_ROOT_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)PEM";

#ifdef POCKETINK_OTA_ROOT_CA
constexpr const char* ROOT_CA = POCKETINK_OTA_ROOT_CA;
#else
constexpr const char* ROOT_CA = PUBLIC_ROOT_CA;
#endif

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool decodeSha256(const char* text, std::array<uint8_t, 32>& digest) {
  if (strlen(text) != digest.size() * 2) return false;
  for (size_t i = 0; i < digest.size(); ++i) {
    const int high = hexDigit(text[i * 2]);
    const int low = hexDigit(text[i * 2 + 1]);
    if (high < 0 || low < 0) return false;
    digest[i] = static_cast<uint8_t>(high << 4 | low);
  }
  return true;
}

HttpDownloader::FetchOptions otaFetchOptions() {
  HttpDownloader::FetchOptions options;
  options.rootCA = ROOT_CA;
  options.requireVerifiedHttps = true;
  return options;
}

bool tlsHeapAvailable() {
  const auto heap = HalMemory::getInternalHeap();
  LOG_INF("OTA", "TLS preflight: free=%u largest=%u", static_cast<unsigned>(heap.freeBytes),
          static_cast<unsigned>(heap.largestBlockBytes));
  if (heap.freeBytes >= HttpDownloader::MIN_TLS_FREE_HEAP &&
      heap.largestBlockBytes >= HttpDownloader::MIN_TLS_MAX_ALLOC) {
    return true;
  }
  LOG_ERR("OTA", "Insufficient internal heap for verified TLS");
  return false;
}

}  // namespace

OtaUpdater::OtaUpdaterError OtaUpdater::checkForUpdate() {
  updateAvailable = false;
  latestVersion.clear();
  otaUrl.clear();
  otaSize = 0;
  totalSize = 0;
  processedSize = 0;

  const OtaManifestParser::Identity identity{"eegoread-a4", "eego_a4",    "ESP32-S3",     APP_OFFSET,
                                             APP_CAPACITY,  TABLE_SHA256, SELECTOR_SHA256};
  auto parser = makeUniqueNoThrow<OtaManifestParser>(identity);
  if (!parser) {
    LOG_ERR("OTA", "OOM: manifest parser (%u bytes)", static_cast<unsigned>(sizeof(OtaManifestParser)));
    return OOM_ERROR;
  }

  if (!tlsHeapAvailable()) return OOM_ERROR;

  size_t manifestSize = 0;
  const bool fetchOk = HttpDownloader::fetchUrl(
      POCKETINK_OTA_MANIFEST_URL,
      [&](const uint8_t* data, size_t len) {
        if (len > MAX_MANIFEST_SIZE - manifestSize) return false;
        manifestSize += len;
        parser->feed(reinterpret_cast<const char*>(data), len);
        return true;
      },
      otaFetchOptions());
  if (!fetchOk) {
    if (HttpDownloader::lastStatus() == 404) {
      LOG_INF("OTA", "No update manifest is published");
      return NO_UPDATE;
    }
    LOG_ERR("OTA", "Verified manifest fetch failed (HTTP %d)", HttpDownloader::lastStatus());
    return HTTP_ERROR;
  }
  if (!parser->valid()) {
    LOG_ERR("OTA", "Invalid or incomplete OTA manifest");
    return JSON_PARSE_ERROR;
  }
  if (!parser->enabled()) {
    LOG_INF("OTA", "OTA is disabled by the manifest");
    return NO_UPDATE;
  }
  if (!parser->foundUpdate()) {
    LOG_INF("OTA", "No stable A4 entry matches this device and partition layout");
    return NO_UPDATE;
  }
  if (!decodeSha256(parser->getSha256(), expectedSha256)) {
    LOG_ERR("OTA", "Invalid SHA-256 in manifest");
    return JSON_PARSE_ERROR;
  }
  if (!freeink::SecureHttpClient::resolveUrl(POCKETINK_OTA_MANIFEST_URL, parser->getBinary(), otaUrl)) {
    LOG_ERR("OTA", "Cannot resolve firmware URL");
    return HTTP_ERROR;
  }

  latestVersion = parser->getVersion();
  otaSize = parser->getSize();
  totalSize = otaSize;
  updateAvailable = true;
  LOG_INF("OTA", "Found stable version %s, %u bytes", latestVersion.c_str(), static_cast<unsigned>(otaSize));
  return OK;
}

bool OtaUpdater::isUpdateNewer() const {
  if (!updateAvailable || latestVersion.empty()) return false;
  return ota_version::isNewerThan(latestVersion.c_str(), CROSSPOINT_VERSION);
}

const std::string& OtaUpdater::getLatestVersion() const { return latestVersion; }

OtaUpdater::OtaUpdaterError OtaUpdater::installUpdate(ProgressCallback onProgress, void* ctx) {
  if (!isUpdateNewer()) return UPDATE_OLDER_ERROR;
  if (!tlsHeapAvailable()) return OOM_ERROR;

  const esp_partition_t* updatePartition = esp_ota_get_next_update_partition(nullptr);
  if (!updatePartition) {
    LOG_ERR("OTA", "No OTA partition available");
    return INTERNAL_UPDATE_ERROR;
  }
  if (updatePartition->address != APP_OFFSET && updatePartition->address != APP_OFFSET + APP_CAPACITY) {
    LOG_ERR("OTA", "Unexpected update partition address: 0x%x", static_cast<unsigned>(updatePartition->address));
    return INTERNAL_UPDATE_ERROR;
  }
  if (updatePartition->size != APP_CAPACITY || otaSize < 64 * 1024 || otaSize > updatePartition->size) {
    LOG_ERR("OTA", "Image or partition size mismatch: image=%u partition=%u", static_cast<unsigned>(otaSize),
            static_cast<unsigned>(updatePartition->size));
    return INTEGRITY_ERROR;
  }

  esp_ota_handle_t otaHandle = 0;
  esp_err_t esp_err = esp_ota_begin(updatePartition, otaSize, &otaHandle);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_ota_begin failed: %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);

  processedSize = 0;
  int lastReportedPct = -1;
  bool flashOk = true;
  bool sizeOk = true;
  uint8_t header[14];
  size_t headerLen = 0;
  bool wrongChip = false;
  board_tag::Scanner tagScanner;
  const bool fetchOk = HttpDownloader::fetchUrl(
      otaUrl,
      [&](const uint8_t* data, size_t len) {
        if (len > otaSize - processedSize) {
          sizeOk = false;
          return false;
        }
        if (headerLen < sizeof(header)) {
          const size_t take = std::min(len, sizeof(header) - headerLen);
          std::memcpy(header + headerLen, data, take);
          headerLen += take;
          if (headerLen == sizeof(header)) {
            uint16_t imageChip;
            std::memcpy(&imageChip, header + 12, sizeof(imageChip));
            const uint16_t deviceChip = firmware_flash::runningPartitionChipId();
            if (header[0] != 0xE9 || deviceChip == 0xFFFF || imageChip != deviceChip) {
              LOG_ERR("OTA", "Wrong image header or chip: image=0x%04X device=0x%04X", imageChip, deviceChip);
              wrongChip = true;
              return false;
            }
          }
        }
        tagScanner.feed(data, len);
        if (tagScanner.mismatch()) {
          LOG_ERR("OTA", "Wrong board: image=%s device=%.*s", tagScanner.foundName(),
                  static_cast<int>(board_tag::boardNameLen()), board_tag::boardName());
          return false;
        }
        mbedtls_sha256_update(&sha, data, len);
        if (esp_ota_write(otaHandle, data, len) != ESP_OK) {
          flashOk = false;
          return false;
        }
        processedSize += len;
        if (onProgress) {
          const int pct = static_cast<int>(static_cast<uint64_t>(processedSize) * 100 / totalSize);
          if (pct != lastReportedPct) {
            lastReportedPct = pct;
            onProgress(ctx);
          }
        }
        return true;
      },
      otaFetchOptions());

  if (wrongChip || tagScanner.mismatch()) {
    LOG_ERR("OTA", "Install aborted: wrong device");
    esp_ota_abort(otaHandle);
    mbedtls_sha256_free(&sha);
    return WRONG_DEVICE_ERROR;
  }
  if (!fetchOk || !flashOk || !sizeOk) {
    LOG_ERR("OTA", "Install failed (%s)", !sizeOk ? "too many bytes" : flashOk ? "download" : "flash write");
    esp_ota_abort(otaHandle);
    mbedtls_sha256_free(&sha);
    return !sizeOk ? INTEGRITY_ERROR : flashOk ? HTTP_ERROR : INTERNAL_UPDATE_ERROR;
  }
  if (processedSize != otaSize) {
    LOG_ERR("OTA", "Truncated image: got=%u expected=%u", static_cast<unsigned>(processedSize),
            static_cast<unsigned>(otaSize));
    esp_ota_abort(otaHandle);
    mbedtls_sha256_free(&sha);
    return INTEGRITY_ERROR;
  }
  if (!tagScanner.matched()) {
    LOG_ERR("OTA", "Install aborted: board tag is missing");
    esp_ota_abort(otaHandle);
    mbedtls_sha256_free(&sha);
    return WRONG_DEVICE_ERROR;
  }

  std::array<uint8_t, 32> actualSha256{};
  mbedtls_sha256_finish(&sha, actualSha256.data());
  mbedtls_sha256_free(&sha);
  if (actualSha256 != expectedSha256) {
    LOG_ERR("OTA", "Install aborted: SHA-256 differs from manifest");
    esp_ota_abort(otaHandle);
    return INTEGRITY_ERROR;
  }

  esp_err = esp_ota_end(otaHandle);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_ota_end failed: %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  esp_err = esp_ota_set_boot_partition(updatePartition);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_ota_set_boot_partition failed: %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  LOG_INF("OTA", "Update verified; %s marked NEW for first boot", updatePartition->label);
  return OK;
}

#else

OtaUpdater::OtaUpdaterError OtaUpdater::checkForUpdate() { return NO_UPDATE; }

bool OtaUpdater::isUpdateNewer() const { return false; }

const std::string& OtaUpdater::getLatestVersion() const { return latestVersion; }

OtaUpdater::OtaUpdaterError OtaUpdater::installUpdate(ProgressCallback, void*) { return NO_UPDATE; }

#endif
