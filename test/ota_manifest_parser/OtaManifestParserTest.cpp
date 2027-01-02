#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "lib/JsonParser/OtaManifestParser.h"

namespace {

const char kTable[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
const char kSelector[] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
const char kSha[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
const char kOtherTable[] = "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc";
const char kOtherSelector[] = "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd";
const OtaManifestParser::Identity kIdentity{"eegoread-a4", "eego_a4", "ESP32-S3", 0x10000, 0x640000, kTable, kSelector};

std::string manifest(const char* enabled = "true", const char* channel = "stable") {
  return std::string(R"({"enabled":)") + enabled + R"(,"releases":[{
    "device":"eegoread-a4",
    "board":"eego_a4",
    "chip":"ESP32-S3",
    "version":"0.1.0",
    "channel":")" +
         channel + R"(",
    "binary":"pocketink-v0.1.0-eegoread-a4.bin",
    "size":5545616,
    "sha256":")" +
         kSha + R"(",
    "layout":{"offset":65536,"capacity":6553600,"table":")" +
         kTable + R"(","selector":")" + kSelector + R"(","boot":"ignored-by-selection"}
  }]})";
}

void feedBytes(OtaManifestParser& parser, const std::string& json) {
  for (char c : json) parser.feed(&c, 1);
}

void expectSelected(OtaManifestParser& parser) {
  ASSERT_TRUE(parser.valid());
  ASSERT_TRUE(parser.enabled());
  ASSERT_TRUE(parser.foundUpdate());
  EXPECT_STREQ(parser.getVersion(), "0.1.0");
  EXPECT_STREQ(parser.getBinary(), "pocketink-v0.1.0-eegoread-a4.bin");
  EXPECT_EQ(parser.getSize(), 5545616u);
  EXPECT_STREQ(parser.getSha256(), kSha);
}

}  // namespace

TEST(OtaManifestParser, SelectsStableA4WithArbitraryChunking) {
  const std::string json = manifest();
  for (size_t split = 0; split <= json.size(); ++split) {
    OtaManifestParser parser(kIdentity);
    parser.feed(json.data(), split);
    parser.feed(json.data() + split, json.size() - split);
    expectSelected(parser);
  }
}

TEST(OtaManifestParser, AcceptsLemurInkBinaryName) {
  std::string json = manifest();
  const std::string legacy = "pocketink-v0.1.0-eegoread-a4.bin";
  const std::string current = "lemurink-v0.1.0-eegoread-a4.bin";
  const size_t at = json.find(legacy);
  ASSERT_NE(at, std::string::npos);
  json.replace(at, legacy.size(), current);
  OtaManifestParser parser(kIdentity);
  feedBytes(parser, json);
  ASSERT_TRUE(parser.valid());
  ASSERT_TRUE(parser.foundUpdate());
  EXPECT_STREQ(parser.getBinary(), current.c_str());
}

TEST(OtaManifestParser, AcceptsDisabledManifestWithoutEnablingUpdate) {
  OtaManifestParser parser(kIdentity);
  feedBytes(parser, manifest("false"));
  ASSERT_TRUE(parser.valid());
  EXPECT_FALSE(parser.enabled());
  EXPECT_TRUE(parser.foundUpdate());
}

TEST(OtaManifestParser, IgnoresBetaInStableOnlyClient) {
  OtaManifestParser parser(kIdentity);
  feedBytes(parser, manifest("true", "beta"));
  ASSERT_TRUE(parser.valid());
  EXPECT_FALSE(parser.foundUpdate());
}

TEST(OtaManifestParser, RejectsDuplicateMatchingEntries) {
  std::string json = manifest();
  const size_t close = json.rfind("]}");
  ASSERT_NE(close, std::string::npos);
  const std::string entry =
      json.substr(json.find('{', json.find("[")) + 1, json.rfind('}', close) - json.find('{', json.find("[")));
  json.insert(close, "," + entry);
  OtaManifestParser parser(kIdentity);
  feedBytes(parser, json);
  EXPECT_FALSE(parser.valid());
}

TEST(OtaManifestParser, RejectsMismatchedIdentityAndLayout) {
  const std::pair<const char*, const char*> replacements[] = {
      {"eegoread-a4", "eegoread-a4-lite"},
      {"eego_a4", "x4pro"},
      {"ESP32-S3", "ESP32-C3"},
      {"65536", "131072"},
      {"6553600", "6553601"},
      {kTable, kOtherTable},
      {kSelector, kOtherSelector},
  };
  for (const auto& [from, to] : replacements) {
    std::string json = manifest();
    const size_t at = json.find(from);
    ASSERT_NE(at, std::string::npos) << from;
    json.replace(at, strlen(from), to);
    OtaManifestParser parser(kIdentity);
    feedBytes(parser, json);
    ASSERT_TRUE(parser.valid()) << from;
    EXPECT_FALSE(parser.foundUpdate()) << from;
  }
}

TEST(OtaManifestParser, RejectsMissingDigestAndInvalidDigest) {
  std::string json = manifest();
  const std::string digestField = std::string(",\n    \"sha256\":\"") + kSha + "\"";
  ASSERT_NE(json.find(digestField), std::string::npos);
  json.erase(json.find(digestField), digestField.size());
  OtaManifestParser missing(kIdentity);
  feedBytes(missing, json);
  EXPECT_FALSE(missing.valid());

  json = manifest();
  const size_t at = json.find(kSha);
  json.replace(at, 64, std::string(64, 'z'));
  OtaManifestParser invalid(kIdentity);
  feedBytes(invalid, json);
  EXPECT_FALSE(invalid.valid());
}

TEST(OtaManifestParser, RejectsUnsafeBinaryName) {
  const std::string name = "pocketink-v0.1.0-eegoread-a4.bin";
  for (const char* bad : {"../private.bin", "pocketink-v.bin", "lemurink-v.bin"}) {
    std::string json = manifest();
    const size_t at = json.find(name);
    json.replace(at, name.size(), bad);
    OtaManifestParser parser(kIdentity);
    feedBytes(parser, json);
    EXPECT_FALSE(parser.valid()) << bad;
  }
}

TEST(OtaManifestParser, RejectsZeroSize) {
  std::string json = manifest();
  const size_t at = json.find("5545616");
  json.replace(at, 7, "0");
  OtaManifestParser parser(kIdentity);
  feedBytes(parser, json);
  EXPECT_FALSE(parser.valid());
}

TEST(OtaManifestParser, RejectsTruncatedAndMalformedDocuments) {
  const std::string json = manifest();
  for (size_t cut = 0; cut < json.size(); ++cut) {
    OtaManifestParser parser(kIdentity);
    parser.feed(json.data(), cut);
    EXPECT_FALSE(parser.valid()) << cut;
  }
  OtaManifestParser malformed(kIdentity);
  const std::string bad = "{\"enabled\":tru,\"releases\":[]}";
  feedBytes(malformed, bad);
  EXPECT_FALSE(malformed.valid());
}

TEST(OtaManifestParser, RequiresEnabledAndReleaseCollection) {
  OtaManifestParser missingEnabled(kIdentity);
  feedBytes(missingEnabled, "{\"releases\":[]}");
  EXPECT_FALSE(missingEnabled.valid());
  OtaManifestParser missingReleases(kIdentity);
  feedBytes(missingReleases, "{\"enabled\":true}");
  EXPECT_FALSE(missingReleases.valid());
}
