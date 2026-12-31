#include "BookProgress.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Txt.h>
#include <Xtc.h>

#include <algorithm>

namespace {
uint32_t readLe32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
}  // namespace

BookProgress savedBookProgress(const std::string& path, bool unopened) {
  if (!Storage.exists(path.c_str())) return {};
  uint8_t data[10]{};
  if (FsHelpers::hasReflowableBookExtension(path)) {
    const auto cache = Epub::findCachePath(path, "/.crosspoint");
    HalFile file;
    const auto record = cache + "/progress.bin";
    if (!Storage.exists(record.c_str())) return {.unread = unopened && !Storage.exists(cache.c_str())};
    if (!Storage.openFileForRead("HOME", record, file)) return {};
    const auto size = file.size();
    if ((size != 4 && size != 6 && size != 10) || file.read(data, size) != static_cast<int>(size)) return {};
    file.close();
    const uint16_t spine = data[0] | (data[1] << 8);
    const int page = data[2] | (data[3] << 8);
    const int total = size >= 6 ? data[4] | (data[5] << 8) : 0;
    uint32_t before, through, bookSize, first;
    uint16_t spineCount = 0;
    if (!BookMetadataCache::readProgressSizes(cache, spine, before, through, bookSize, first, &spineCount)) return {};
    if (Txt::isTxtOrMd(path) && !Txt::validateCache(path, cache, first)) return {};
    // Measured at the page end, like the reader. Only the end-of-book position (spine == count) reads 100%.
    const float fraction = total > 0 && page != UINT16_MAX ? std::clamp(float(page + 1) / total, 0.0f, 1.0f) : 0;
    const float progress = (float(before) + fraction * float(through - before)) / float(bookSize);
    return BookProgress::atPageEnd(progress, page, total, spine == spineCount);
  }
  if (FsHelpers::hasXtcExtension(path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(path, "/.crosspoint");
    if (!xtc) {
      LOG_ERR("HOME", "OOM: XTC progress metadata");
      return {};
    }
    HalFile file;
    if (!Storage.openFileForRead("HOME", xtc->getCachePath() + "/progress.bin", file) || file.read(data, 4) != 4)
      return {};
    file.close();
    if (!xtc->load()) return {};
    const uint32_t page = readLe32(data);
    if (xtc->getPageCount() == 0) return {};
    if (page >= xtc->getPageCount()) return {100};
    return {static_cast<int>(xtc->calculateProgress(page)), static_cast<int>(page + 1),
            static_cast<int>(xtc->getPageCount())};
  }
  return {};
}

int loadBookProgress(const std::string& path) { return savedBookProgress(path).percent; }
