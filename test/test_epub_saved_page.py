"""Compile the production EPUB progress load/save with storage stubs."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()


def between(start, end):
    return start + source.split(start, 1)[1].split(end, 1)[0]


load = between("  bool progressLoaded = false;", "  // A finished book reopens on its last page.")
save = between("bool EpubReaderActivity::saveProgress(", "void EpubReaderActivity::rememberCurrentContentOffset(")
save_after_render = between("  if (currentSpineIndex != lastSavedSpineIndex ||", "  showPendingSyncSaveError();")

harness = r"""
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#define LOG_ERR(...) ((void)0)
#define LOG_DBG(...) ((void)0)
struct HalFile {
  std::string data;
  size_t size() const { return data.size(); }
  int read(void* out, size_t size) {
    const size_t count = std::min(size, data.size());
    std::memcpy(out, data.data(), count);
    return static_cast<int>(count);
  }
};
struct FakeStorage {
  std::optional<std::string> file;
  bool cardFails = false;
  // A card error looks the same as a missing file, as on the device.
  bool exists(const char*) const { return file && !cardFails; }
  bool openFileForRead(const char*, const std::string&, HalFile& out) const {
    if (!file || cardFails) return false;
    out.data = *file;
    return true;
  }
} Storage;
struct Epub {
  int textSpine = 0;
  std::string getCachePath() const { return "/cache"; }
  int getSpineItemsCount() const { return 5; }
  int getSpineIndexForTextReference() const { return textSpine; }
};
std::string saved(int spine, int page, int pages = 0) {
  return std::string{static_cast<char>(spine), 0, static_cast<char>(page), 0, static_cast<char>(pages), 0};
}
namespace EpubReaderUtils {
bool saveProgress(const Epub&, int spine, int page, int pages, std::optional<uint32_t>) {
  if (Storage.cardFails) return false;
  Storage.file = saved(spine, page, pages);
  return true;
}
}  // namespace EpubReaderUtils
struct Section {
  int currentPage = 0;
  int pageCount = 10;
  bool isBuilding() const { return false; }
  std::optional<int> getPageForVisibleTextOffset(uint32_t offset) const { return offset/100; }
  int estimatedTotalPages() const { return pageCount; }
  std::optional<uint32_t> getVisibleTextOffsetForPage(uint16_t) const { return std::nullopt; }
};
struct EpubReaderActivity {
  std::shared_ptr<Epub> epub = std::make_shared<Epub>();
  std::unique_ptr<Section> section;
  int currentSpineIndex = 0;
  int nextPageNumber = 0;
  int cachedSpineIndex = 0;
  int cachedChapterTotalPageCount = 0;
  std::optional<uint32_t> cachedVisibleTextOffset;
  std::optional<uint32_t> currentPageVisibleOffset;
  int fallbackSpineIndex = -1;
  int lastSavedSpineIndex = -1;
  int lastSavedPage = -1;
  int lastSavedPageCount = -1;
  bool pendingSyncSaveError = false;
  bool lastSavedAtEnd = false;
  bool onLastPageOfBook() const { return currentSpineIndex == 4 && section->currentPage == 9; }
  bool saveProgress(int spineIndex, int currentPage, int pageCount);
  void load() {
""" + load + r"""
  }
  bool applyDeferredReposition();
  void clearDeferredReposition();
  void paint() {
    if (!section) {
      section = std::make_unique<Section>();
      section->currentPage = nextPageNumber;
    }
    const int estimatedTotalPages = section->estimatedTotalPages();
""" + save_after_render + r"""
  }
  void show(int spine, int page) {
    currentSpineIndex = spine;
    section->currentPage = page;
    paint();
  }
};
""" + between("bool EpubReaderActivity::applyDeferredReposition()", "bool EpubReaderActivity::saveProgress(") + save + r"""
// The card recovers between loading the book and painting its first page.
EpubReaderActivity open(int textSpine, bool loadFails = false) {
  EpubReaderActivity reader;
  reader.epub->textSpine = textSpine;
  Storage.cardFails = loadFails;
  reader.load();
  Storage.cardFails = false;
  reader.paint();
  return reader;
}
bool at(const EpubReaderActivity& reader, int spine, int page) {
  return reader.currentSpineIndex == spine && reader.section->currentPage == page;
}
void check(const int textSpine) {
  const std::string deep = saved(3, 7, 10);

  // A new book opens at its text and saves that.
  Storage.file.reset();
  assert(at(open(textSpine), textSpine, 0));
  assert(Storage.file == saved(textSpine, 0, 10));

  // Every accepted size is restored; paging back to the opening page is saved.
  for (const size_t size : {4, 6, 10}) {
    Storage.file = deep;
    Storage.file->resize(size);
    auto reader = open(textSpine);
    assert(at(reader, 3, 7));
    reader.show(textSpine, 0);
    assert(Storage.file == saved(textSpine, 0, 10));
  }

  // A card error on open keeps the saved position, and the next open finds it.
  Storage.file = deep;
  auto reader = open(textSpine, true);
  assert(at(reader, textSpine, 0));
  reader.section->pageCount = 12;  // the chapter total grows while it is laid out
  reader.paint();
  assert(reader.saveProgress(textSpine, 0, 12));  // a sync started here goes ahead
  assert(Storage.file == deep);
  assert(at(open(textSpine), 3, 7));

  // Any move saves again, including going back to the opening page.
  reader = open(textSpine, true);
  reader.show(textSpine, 1);
  assert(Storage.file == saved(textSpine, 1, 10));
  reader.show(textSpine, 0);
  assert(Storage.file == saved(textSpine, 0, 10));
  Storage.file = deep;
  reader = open(textSpine, true);
  reader.show(textSpine + 1, 0);
  assert(Storage.file == saved(textSpine + 1, 0, 10));
  Storage.file = deep;
  reader = open(textSpine, true);
  reader.show(4, 9);
  assert(Storage.file == saved(5, 0));

  // A failed save does not count as knowing the position.
  Storage.file = deep;
  reader = open(textSpine, true);
  Storage.cardFails = true;
  reader.show(textSpine, 1);
  assert(reader.pendingSyncSaveError);
  Storage.cardFails = false;
  assert(reader.saveProgress(textSpine, 0, 10));
  assert(Storage.file == deep);

  // Deleting the cache removes the file, so the position is saved again.
  Storage.file.reset();
  assert(reader.saveProgress(textSpine, 0, 10));
  assert(Storage.file == saved(textSpine, 0, 10));

  for (size_t size : {5, 7, 11}) {
    Storage.file = deep;
    Storage.file->resize(size);
    const auto original = Storage.file;
    assert(at(open(textSpine), textSpine, 0) && Storage.file == original);
  }
  Storage.file = saved(7, 3, 10);
  assert(at(open(textSpine), textSpine, 0) && Storage.file == saved(7, 3, 10));

  // A file of the wrong size is kept on open and replaced after a move.
  Storage.file = "x";
  reader = open(textSpine);
  assert(at(reader, textSpine, 0) && Storage.file == "x");
  reader.show(textSpine, 2);
  assert(Storage.file == saved(textSpine, 2, 10));
}
int main() {
  Storage.file = saved(3, 2, 20) + std::string("\x90\x01\0\0", 4);
  auto reader = open(0);
  assert(reader.applyDeferredReposition() && at(reader, 3, 4));
  check(0);
  check(2);
}
"""

with tempfile.TemporaryDirectory(prefix="epub-saved-page-") as directory:
    path = Path(directory)
    (path / "test.cpp").write_text(harness)
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    str(path / "test.cpp"), "-o", str(path / "test")], check=True)
    subprocess.run([str(path / "test")], check=True)
print("EPUB saved page tests passed")

atomic = r"""
#include <cassert>
#include "ProgressFile.h"
int main() {
  const std::string base="/cache", path=base+"/progress.bin";
  const uint8_t bytes[]={1,0,2,0,3,0};
  for(int failure=0;failure<5;failure++){
    fake::reset();
    fake::add(path,"oldpos");
    if (failure==0) fake::shortWrite=3;
    if (failure==1) fake::failRename=1;
    if (failure==2) fake::failRename=0;
    if (failure==3) fake::failRead=0;
    if (failure==4) fake::failClosePath=path+".tmp";
    assert(!ProgressFile::writeAtomic(base,bytes,6));
    HalFile file;
    assert(Storage.openFileForRead("test",path,file));
    char read[6];
    assert(file.read(read,6)==6 && std::string(read,6)=="oldpos");
  }
  fake::reset();
  fake::add(path+".bak","oldpos");
  assert(ProgressFile::recover(base));
  assert(Storage.exists(path.c_str()));
  assert(ProgressFile::writeAtomic(base,bytes,6));
}
"""
with tempfile.TemporaryDirectory() as work:
    src=Path(work)/"atomic.cpp"
    src.write_text(atomic)
    subprocess.run(["c++","-std=c++20","-Itest/library_builder/stubs","-Isrc/activities/reader",str(src),
                    "-o",work+"/atomic"],check=True,cwd=ROOT)
    subprocess.run([work+"/atomic"],check=True)
print("Progress replacement tests passed")
