#include "OtaManifestParser.h"

#include <charconv>
#include <cstring>

namespace {

bool keyEquals(const char* key, size_t len, const char* expected) {
  return strlen(expected) == len && memcmp(key, expected, len) == 0;
}

bool valueEquals(const char* value, const char* expected) { return strcmp(value, expected) == 0; }

}  // namespace

OtaManifestParser::OtaManifestParser(const Identity& expected)
    : parser(JsonCallbacks{this, sOnKey, sOnString, sOnNumber, sOnBool, sOnNull, sOnObjectStart, sOnObjectEnd,
                           sOnArrayStart, sOnArrayEnd}),
      identity(expected) {}

void OtaManifestParser::feed(const char* data, size_t len) {
  if (invalid) return;
  parser.feed(data, len);
  if (parser.hasError()) invalid = true;
}

bool OtaManifestParser::valid() const {
  return !invalid && !parser.hasError() && rootSeen && rootClosed && depth == 0 && enabledSeen && releasesSeen &&
         releasesClosed;
}

void OtaManifestParser::resetRelease() {
  current = Release{};
  releaseDepth = depth + 1;
  layoutDepth = 0;
  inRelease = true;
}

bool OtaManifestParser::copy(char* destination, size_t destinationSize, const char* value, size_t len) {
  if (len >= destinationSize) {
    invalid = true;
    return false;
  }
  memcpy(destination, value, len);
  destination[len] = '\0';
  return true;
}

bool OtaManifestParser::number(uint32_t& destination, const char* value, size_t len) {
  uint32_t parsed = 0;
  const auto result = std::from_chars(value, value + len, parsed);
  if (result.ec != std::errc{} || result.ptr != value + len) {
    invalid = true;
    return false;
  }
  destination = parsed;
  return true;
}

bool OtaManifestParser::number(size_t& destination, const char* value, size_t len) {
  size_t parsed = 0;
  const auto result = std::from_chars(value, value + len, parsed);
  if (result.ec != std::errc{} || result.ptr != value + len) {
    invalid = true;
    return false;
  }
  destination = parsed;
  return true;
}

bool OtaManifestParser::validSha256(const char* value) {
  if (strlen(value) != 64) return false;
  for (size_t i = 0; i < 64; ++i) {
    const char c = value[i];
    if ((c < '0' || c > '9') && (c < 'a' || c > 'f') && (c < 'A' || c > 'F')) return false;
  }
  return true;
}

bool OtaManifestParser::validBinary(const char* value) {
  constexpr char prefix[] = "lemurink-v";
  constexpr char legacyPrefix[] = "pocketink-v";
  constexpr char suffix[] = ".bin";
  const size_t len = strlen(value);
  const bool legacy = strncmp(value, legacyPrefix, sizeof(legacyPrefix) - 1) == 0;
  const bool validPrefix = legacy || strncmp(value, prefix, sizeof(prefix) - 1) == 0;
  const size_t prefixLength = legacy ? sizeof(legacyPrefix) - 1 : sizeof(prefix) - 1;
  if (len <= prefixLength + sizeof(suffix) - 1 || !validPrefix ||
      strcmp(value + len - (sizeof(suffix) - 1), suffix) != 0) {
    return false;
  }
  for (size_t i = 0; i < len; ++i) {
    const char c = value[i];
    if ((c < 'a' || c > 'z') && (c < 'A' || c > 'Z') && (c < '0' || c > '9') && c != '-' && c != '_' && c != '.') {
      return false;
    }
  }
  return true;
}

bool OtaManifestParser::identityMatches(const Release& release) const {
  return valueEquals(release.device, identity.device) && valueEquals(release.board, identity.board) &&
         valueEquals(release.chip, identity.chip) && valueEquals(release.channel, "stable") &&
         release.offset == identity.offset && release.capacity == identity.capacity &&
         valueEquals(release.table, identity.table) && valueEquals(release.selector, identity.selector);
}

bool OtaManifestParser::requiredFieldsPresent(const Release& release) const {
  constexpr uint16_t required = static_cast<uint16_t>(1U << static_cast<uint8_t>(Field::COUNT)) - 1;
  return release.present == required;
}

void OtaManifestParser::commitRelease() {
  inRelease = false;
  releaseDepth = 0;
  layoutDepth = 0;
  if (!identityMatches(current)) return;
  if (updateFound || !requiredFieldsPresent(current) || current.size == 0 || !validSha256(current.sha256) ||
      !validBinary(current.binary)) {
    invalid = true;
    return;
  }
  strcpy(selectedVersion, current.version);
  strcpy(selectedBinary, current.binary);
  strcpy(selectedSha256, current.sha256);
  selectedSize = current.size;
  updateFound = true;
}

void OtaManifestParser::sOnKey(void* ctx, const char* key, size_t len) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  self->lastKey = Key::NONE;
  if (self->depth == 1) {
    if (keyEquals(key, len, "enabled"))
      self->lastKey = Key::ENABLED;
    else if (keyEquals(key, len, "releases"))
      self->lastKey = Key::RELEASES;
    return;
  }
  if (self->inRelease && self->depth == self->releaseDepth) {
    if (keyEquals(key, len, "device"))
      self->lastKey = Key::DEVICE;
    else if (keyEquals(key, len, "board"))
      self->lastKey = Key::BOARD;
    else if (keyEquals(key, len, "chip"))
      self->lastKey = Key::CHIP;
    else if (keyEquals(key, len, "version"))
      self->lastKey = Key::VERSION;
    else if (keyEquals(key, len, "channel"))
      self->lastKey = Key::CHANNEL;
    else if (keyEquals(key, len, "binary"))
      self->lastKey = Key::BINARY;
    else if (keyEquals(key, len, "size"))
      self->lastKey = Key::SIZE;
    else if (keyEquals(key, len, "sha256"))
      self->lastKey = Key::SHA256;
    else if (keyEquals(key, len, "layout"))
      self->lastKey = Key::LAYOUT;
    return;
  }
  if (self->inRelease && self->layoutDepth != 0 && self->depth == self->layoutDepth) {
    if (keyEquals(key, len, "offset"))
      self->lastKey = Key::OFFSET;
    else if (keyEquals(key, len, "capacity"))
      self->lastKey = Key::CAPACITY;
    else if (keyEquals(key, len, "table"))
      self->lastKey = Key::TABLE;
    else if (keyEquals(key, len, "selector"))
      self->lastKey = Key::SELECTOR;
  }
}

void OtaManifestParser::sOnString(void* ctx, const char* value, size_t len) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  switch (self->lastKey) {
    case Key::DEVICE:
      self->mark(Field::DEVICE);
      self->copy(self->current.device, sizeof(self->current.device), value, len);
      break;
    case Key::BOARD:
      self->mark(Field::BOARD);
      self->copy(self->current.board, sizeof(self->current.board), value, len);
      break;
    case Key::CHIP:
      self->mark(Field::CHIP);
      self->copy(self->current.chip, sizeof(self->current.chip), value, len);
      break;
    case Key::VERSION:
      self->mark(Field::VERSION);
      self->copy(self->current.version, sizeof(self->current.version), value, len);
      break;
    case Key::CHANNEL:
      self->mark(Field::CHANNEL);
      self->copy(self->current.channel, sizeof(self->current.channel), value, len);
      break;
    case Key::BINARY:
      self->mark(Field::BINARY);
      self->copy(self->current.binary, sizeof(self->current.binary), value, len);
      break;
    case Key::SHA256:
      self->mark(Field::SHA256);
      self->copy(self->current.sha256, sizeof(self->current.sha256), value, len);
      break;
    case Key::TABLE:
      self->mark(Field::TABLE);
      self->copy(self->current.table, sizeof(self->current.table), value, len);
      break;
    case Key::SELECTOR:
      self->mark(Field::SELECTOR);
      self->copy(self->current.selector, sizeof(self->current.selector), value, len);
      break;
    case Key::NONE:
    case Key::ENABLED:
    case Key::RELEASES:
    case Key::SIZE:
    case Key::LAYOUT:
    case Key::OFFSET:
    case Key::CAPACITY:
      break;
  }
  self->lastKey = Key::NONE;
}

void OtaManifestParser::sOnNumber(void* ctx, const char* value, size_t len) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  switch (self->lastKey) {
    case Key::SIZE:
      self->mark(Field::SIZE);
      self->number(self->current.size, value, len);
      break;
    case Key::OFFSET:
      self->mark(Field::OFFSET);
      self->number(self->current.offset, value, len);
      break;
    case Key::CAPACITY:
      self->mark(Field::CAPACITY);
      self->number(self->current.capacity, value, len);
      break;
    case Key::NONE:
    case Key::ENABLED:
    case Key::RELEASES:
    case Key::DEVICE:
    case Key::BOARD:
    case Key::CHIP:
    case Key::VERSION:
    case Key::CHANNEL:
    case Key::BINARY:
    case Key::SHA256:
    case Key::LAYOUT:
    case Key::TABLE:
    case Key::SELECTOR:
      break;
  }
  self->lastKey = Key::NONE;
}

void OtaManifestParser::sOnBool(void* ctx, bool value) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  if (self->lastKey == Key::ENABLED) {
    if (self->enabledSeen) self->invalid = true;
    self->enabledSeen = true;
    self->enabledValue = value;
  }
  self->lastKey = Key::NONE;
}

void OtaManifestParser::sOnNull(void* ctx) { static_cast<OtaManifestParser*>(ctx)->lastKey = Key::NONE; }

void OtaManifestParser::sOnObjectStart(void* ctx) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  if (self->depth == 0) {
    if (self->rootSeen) self->invalid = true;
    self->rootSeen = true;
  } else if (self->inReleases && self->depth == 2) {
    if (self->inRelease) self->invalid = true;
    self->resetRelease();
  } else if (self->inRelease && self->depth == self->releaseDepth && self->lastKey == Key::LAYOUT) {
    self->layoutDepth = self->depth + 1;
  }
  ++self->depth;
  self->lastKey = Key::NONE;
}

void OtaManifestParser::sOnObjectEnd(void* ctx) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  if (self->inRelease && self->depth == self->layoutDepth) self->layoutDepth = 0;
  if (self->inRelease && self->depth == self->releaseDepth) self->commitRelease();
  if (self->depth == 1) self->rootClosed = true;
  if (self->depth > 0) --self->depth;
  self->lastKey = Key::NONE;
}

void OtaManifestParser::sOnArrayStart(void* ctx) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  if (self->depth == 1 && self->lastKey == Key::RELEASES) {
    if (self->releasesSeen) self->invalid = true;
    self->releasesSeen = true;
    self->inReleases = true;
  }
  ++self->depth;
  self->lastKey = Key::NONE;
}

void OtaManifestParser::sOnArrayEnd(void* ctx) {
  auto* self = static_cast<OtaManifestParser*>(ctx);
  if (self->inReleases && self->depth == 2) {
    self->inReleases = false;
    self->releasesClosed = true;
  }
  if (self->depth > 0) --self->depth;
  self->lastKey = Key::NONE;
}
