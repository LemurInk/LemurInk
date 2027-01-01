#pragma once
#include <string>
class Epub {
 public:
  struct SyncMetadata {
    std::string isbn, asin, series;
    float seriesIndex = 1;
  };
  Epub(const std::string&, const std::string&) {}
  void setupCacheDir() {}
  bool load(bool, bool) { return true; }
  bool loadSyncMetadata(SyncMetadata&) { return false; }
  std::string getTitle() { return "Title"; }
  std::string getAuthor() { return "Author"; }
};
