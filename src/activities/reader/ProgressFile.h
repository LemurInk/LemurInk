#pragma once

#include <HalStorage.h>
#include <Logging.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace ProgressFile {

// SdFat cannot replace in place. If power failed between renames, the
// backup is still authoritative. A leftover .tmp was never committed.
inline bool recover(const std::string& cachePath) {
  const std::string path = cachePath + "/progress.bin";
  const auto backup = path + ".bak";
  if (!Storage.exists(backup.c_str())) return true;
  if (Storage.exists(path.c_str())) return true;
  return Storage.rename(backup.c_str(), path.c_str());
}

inline bool writeAtomic(const std::string& cachePath, const uint8_t* data, size_t len) {
  uint8_t check[10];
  if (!len || len > sizeof(check) || !recover(cachePath)) return false;
  const std::string path = cachePath + "/progress.bin";
  const auto tmp = path + ".tmp";
  const auto backup = path + ".bak";
  {
    HalFile f;
    if (!Storage.openFileForWrite("PRG", tmp, f) || f.write(data, len) != len) return false;
    f.flush();
    if (!f.close()) return false;
  }
  {
    HalFile f;
    if (!Storage.openFileForRead("PRG", tmp, f) || f.size() != len || f.read(check, len) != static_cast<int>(len) ||
        memcmp(check, data, len) != 0 || !f.close())
      return false;
  }
  const bool hadFile = Storage.exists(path.c_str());
  if (hadFile && Storage.exists(backup.c_str()) && !Storage.remove(backup.c_str())) return false;
  if (hadFile && !Storage.rename(path.c_str(), backup.c_str())) return false;
  if (!Storage.rename(tmp.c_str(), path.c_str())) {
    if (hadFile && !Storage.rename(backup.c_str(), path.c_str())) LOG_ERR("PRG", "Recovery required");
    return false;
  }
  if (hadFile) Storage.remove(backup.c_str());
  return true;
}
}  // namespace ProgressFile
