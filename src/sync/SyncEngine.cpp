#include "SyncEngine.h"

#include <KOReaderCredentialStore.h>
#include <KOReaderDocumentId.h>
#include <Logging.h>
#include <PersistableStore.h>
#include <TrustedTime.h>

#include <utility>

#include "BookmarkSync.h"
#include "ReadingSessionLog.h"
#include "SyncRequest.h"
#include "clippings/ClippingSync.h"

namespace {
constexpr char RECEIPT[] = "/.crosspoint/sync-receipt.json";
std::string documentIdFor(const std::string& bookPath, const DocumentMatchMethod method) {
  return method == DocumentMatchMethod::FILENAME ? KOReaderDocumentId::calculateFromFilename(bookPath)
                                                 : KOReaderDocumentId::calculate(bookPath);
}

// Returns false only when clipping sync is enabled and failed.
bool syncExtensions(const std::string& bookPath, const std::string& documentHash) {
  // Gate before allocating buffers or contacting the server.
  const bool clippings = KOREADER_STORE.getSyncClippings();
  const bool extensions = KOREADER_STORE.getServerType() != KOReaderServerType::KOSYNC;
  if (!clippings && !extensions) return true;

  SyncRequest sync;
  if (!KOREADER_STORE.hasCredentials() || !sync.ready()) {
    LOG_ERR("SYNC", "Sync extensions skipped: no credentials or insufficient heap");
    return !clippings;
  }

  const bool clippingsSynced = !clippings || clippingSync::run(sync, bookPath, documentHash);

  // Probe first: a server that does not offer the extensions must never receive this data.
  const std::string bookmarksUrl = KOREADER_STORE.getBaseUrl() + "/api/v1/bookmarks/" + documentHash;
  const bool offered = extensions && sync.supportsDeltaSync(bookmarksUrl + "?cursor=0&limit=1");
  LOG_INF("SYNC", "Extensions: clippings=%d offered=%d", clippingsSynced, offered);
  if (offered) {
    if (!bookmarkSync::run(sync, bookPath, documentHash)) LOG_ERR("SYNC", "Bookmark sync failed");
    if (!readingSessionLog::upload(sync)) LOG_ERR("SYNC", "Reading session upload failed");
    LOG_INF("SYNC", "Bookmarks and reading sessions done");
  }
  return clippingsSynced;
}
}  // namespace

std::string syncEngine::documentId(const std::string& bookPath) {
  return documentIdFor(bookPath, KOREADER_STORE.getMatchMethod());
}

syncEngine::Pull syncEngine::pull(const std::string& bookPath, const bool smartSync) {
  Pull pull;
  const DocumentMatchMethod method = KOREADER_STORE.getMatchMethod();
  pull.documentHash = documentIdFor(bookPath, method);
  if (pull.documentHash.empty()) return pull;

  pull.extensionsSynced = syncExtensions(bookPath, pull.documentHash);
  if (!pull.extensionsSynced) return pull;

  pull.result = KOReaderSyncClient::getProgress(pull.documentHash, pull.remote);
  LOG_DBG("SYNC", "Remote progress: result=%d http=%d doc=%s", pull.result, KOReaderSyncClient::lastHttpCode,
          pull.documentHash.c_str());

  if (smartSync) {
    // The same book may have been synced under the other match method by another device.
    const std::string alternateHash =
        documentIdFor(bookPath, method == DocumentMatchMethod::FILENAME ? DocumentMatchMethod::BINARY
                                                                        : DocumentMatchMethod::FILENAME);
    KOReaderProgress alternate;
    if (!alternateHash.empty() && alternateHash != pull.documentHash &&
        KOReaderSyncClient::getProgress(alternateHash, alternate) == KOReaderSyncClient::OK) {
      if (pull.result == KOReaderSyncClient::NOT_FOUND) {
        pull.remote = std::move(alternate);
        pull.result = KOReaderSyncClient::OK;
      } else {
        pull.alternate = std::move(alternate);
      }
    }
  }
  return pull;
}

KOReaderSyncClient::Error syncEngine::push(const KOReaderProgress& progress) {
  return KOReaderSyncClient::updateProgress(progress);
}

void syncEngine::confirm(const std::string& path) {
  const auto now = trustedtime::trustedNow();
  if (now <= 0 || path.empty() || !KOREADER_STORE.hasCredentials()) return;
  JsonDocument doc;
  doc["account"] = SyncRequest::account();
  doc["path"] = path;
  doc["time"] = now;
  if (!PersistableStoreBase::writeDocToFile(RECEIPT, doc)) LOG_ERR("SYNC", "Could not save confirmation");
}

int64_t syncEngine::lastSuccess(const std::string& path) {
  const auto now = trustedtime::trustedNow();
  if (now <= 0 || path.empty() || !KOREADER_STORE.hasCredentials()) return 0;
  JsonDocument doc;
  if (!PersistableStoreBase::readDocFromFile(RECEIPT, doc) || path != (doc["path"] | "") ||
      SyncRequest::account() != (doc["account"] | ""))
    return 0;
  const auto time = doc["time"].as<int64_t>();
  return time > 0 && time <= now ? time : 0;
}
