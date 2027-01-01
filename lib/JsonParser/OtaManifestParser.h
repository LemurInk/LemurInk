#pragma once

#include <StreamingJsonParser.h>

#include <cstddef>
#include <cstdint>

class OtaManifestParser {
 public:
  struct Identity {
    const char* device;
    const char* board;
    const char* chip;
    uint32_t offset;
    uint32_t capacity;
    const char* table;
    const char* selector;
  };

  explicit OtaManifestParser(const Identity& identity);

  OtaManifestParser(const OtaManifestParser&) = delete;
  OtaManifestParser& operator=(const OtaManifestParser&) = delete;

  void feed(const char* data, size_t len);

  bool valid() const;
  bool enabled() const { return enabledSeen && enabledValue; }
  bool foundUpdate() const { return updateFound; }
  const char* getVersion() const { return selectedVersion; }
  const char* getBinary() const { return selectedBinary; }
  size_t getSize() const { return selectedSize; }
  const char* getSha256() const { return selectedSha256; }

 private:
  enum class Key : uint8_t {
    NONE,
    ENABLED,
    RELEASES,
    DEVICE,
    BOARD,
    CHIP,
    VERSION,
    CHANNEL,
    BINARY,
    SIZE,
    SHA256,
    LAYOUT,
    OFFSET,
    CAPACITY,
    TABLE,
    SELECTOR,
  };

  enum class Field : uint8_t {
    DEVICE,
    BOARD,
    CHIP,
    VERSION,
    CHANNEL,
    BINARY,
    SIZE,
    SHA256,
    OFFSET,
    CAPACITY,
    TABLE,
    SELECTOR,
    COUNT,
  };

  struct Release {
    char device[32] = {};
    char board[24] = {};
    char chip[16] = {};
    char version[32] = {};
    char channel[10] = {};
    char binary[96] = {};
    char sha256[65] = {};
    char table[65] = {};
    char selector[65] = {};
    size_t size = 0;
    uint32_t offset = 0;
    uint32_t capacity = 0;
    uint16_t present = 0;
  };

  static void sOnKey(void* ctx, const char* key, size_t len);
  static void sOnString(void* ctx, const char* value, size_t len);
  static void sOnNumber(void* ctx, const char* value, size_t len);
  static void sOnBool(void* ctx, bool value);
  static void sOnNull(void* ctx);
  static void sOnObjectStart(void* ctx);
  static void sOnObjectEnd(void* ctx);
  static void sOnArrayStart(void* ctx);
  static void sOnArrayEnd(void* ctx);

  void resetRelease();
  void commitRelease();
  void mark(Field field) { current.present |= static_cast<uint16_t>(1U << static_cast<uint8_t>(field)); }
  bool copy(char* destination, size_t destinationSize, const char* value, size_t len);
  bool number(uint32_t& destination, const char* value, size_t len);
  bool number(size_t& destination, const char* value, size_t len);
  static bool validSha256(const char* value);
  static bool validBinary(const char* value);
  bool identityMatches(const Release& release) const;
  bool requiredFieldsPresent(const Release& release) const;

  StreamingJsonParser parser;
  Identity identity;
  Release current;
  Key lastKey = Key::NONE;
  uint8_t depth = 0;
  uint8_t releaseDepth = 0;
  uint8_t layoutDepth = 0;
  bool rootSeen = false;
  bool rootClosed = false;
  bool releasesSeen = false;
  bool releasesClosed = false;
  bool inReleases = false;
  bool inRelease = false;
  bool enabledSeen = false;
  bool enabledValue = false;
  bool invalid = false;
  bool updateFound = false;

  char selectedVersion[32] = {};
  char selectedBinary[96] = {};
  char selectedSha256[65] = {};
  size_t selectedSize = 0;
};
