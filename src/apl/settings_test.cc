// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/settings.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "testing/gunit.h"

namespace mozc {
namespace apl {
namespace {

namespace fs = std::filesystem;

TEST(SettingsTest, Defaults) {
  const Settings settings;
  EXPECT_EQ(settings.layout, "en-GB");
  EXPECT_FALSE(settings.shift_right_alt);
  EXPECT_FALSE(settings.shift_left_ctrl);
  EXPECT_TRUE(settings.shift_right_ctrl);
  EXPECT_FALSE(settings.shift_meta);
  EXPECT_FALSE(settings.shift_left_alt);
  EXPECT_FALSE(settings.shift_caps_lock);
  EXPECT_TRUE(settings.AnyShiftKey());
  EXPECT_EQ(settings.prefix_key, "");
}

class SettingsFileTest : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(::testing::TempDir()) /
           ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir_);
    path_ = dir_ / "profile" / "settings.json";
  }
  void TearDown() override { fs::remove_all(dir_); }

  void WriteRaw(const std::string& content) {
    fs::create_directories(path_.parent_path());
    std::ofstream(path_, std::ios::binary) << content;
  }
  std::string ReadRaw() {
    std::ifstream in(path_, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
  }

  fs::path dir_;
  fs::path path_;
};

TEST_F(SettingsFileTest, MissingFileGivesDefaults) {
  absl::StatusOr<Settings> settings = LoadSettings(path_);
  ASSERT_TRUE(settings.ok()) << settings.status();
  EXPECT_EQ(*settings, Settings());
}

TEST_F(SettingsFileTest, MissingKeysKeepTheirDefaults) {
  WriteRaw("{}");
  absl::StatusOr<Settings> settings = LoadSettings(path_);
  ASSERT_TRUE(settings.ok()) << settings.status();
  EXPECT_EQ(*settings, Settings());

  WriteRaw(R"({"shift_left_ctrl": true})");
  settings = LoadSettings(path_);
  ASSERT_TRUE(settings.ok()) << settings.status();
  EXPECT_EQ(settings->layout, "en-GB");
  EXPECT_FALSE(settings->shift_right_alt);
  EXPECT_TRUE(settings->shift_left_ctrl);
  EXPECT_TRUE(settings->shift_right_ctrl);
}

TEST_F(SettingsFileTest, EmptyLayoutIsKept) {
  WriteRaw(R"({"layout": ""})");
  absl::StatusOr<Settings> settings = LoadSettings(path_);
  ASSERT_TRUE(settings.ok()) << settings.status();
  EXPECT_EQ(settings->layout, "");
}

TEST_F(SettingsFileTest, EverySettingRoundTrips) {
  // Each differs from its default.
  Settings settings;
  settings.layout = "en-US";
  settings.shift_right_alt = true;
  settings.shift_left_alt = true;
  settings.shift_left_ctrl = true;
  settings.shift_right_ctrl = false;
  settings.shift_meta = true;
  settings.shift_caps_lock = true;
  settings.prefix_key = "\"\\⍺";
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  absl::StatusOr<Settings> loaded = LoadSettings(path_);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(*loaded, settings);
}

// The file format: other programs may read and write it.
TEST_F(SettingsFileTest, SaveWritesEverySetting) {
  ASSERT_TRUE(SaveSettings(path_, Settings()).ok());
  EXPECT_EQ(ReadRaw(), R"({
  "layout": "en-GB",
  "prefix_key": "",
  "shift_right_alt": false,
  "shift_left_alt": false,
  "shift_left_ctrl": false,
  "shift_right_ctrl": true,
  "shift_meta": false,
  "shift_caps_lock": false
}
)");
}

TEST_F(SettingsFileTest, SaveReplacesTextThatIsNotUtf8) {
  Settings settings;
  settings.prefix_key = "\xff";
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  absl::StatusOr<Settings> loaded = LoadSettings(path_);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->prefix_key, "\uFFFD");
}

TEST_F(SettingsFileTest, SaveCreatesTheDirectoryAndLoadReadsItBack) {
  Settings settings;
  settings.layout = "en-US";
  settings.shift_meta = true;
  settings.prefix_key = "`";
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  EXPECT_TRUE(fs::exists(path_));
  EXPECT_FALSE(fs::exists(fs::path(path_) += ".tmp"));
#ifndef _WIN32
  EXPECT_EQ(fs::status(path_.parent_path()).permissions() & fs::perms::all,
            fs::perms::owner_all);
#endif  // _WIN32

  absl::StatusOr<Settings> loaded = LoadSettings(path_);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(*loaded, settings);
}

TEST_F(SettingsFileTest, SaveKeepsOtherKeys) {
  WriteRaw(R"({"later": {"a": [1, null]}, "layout": "en-US"})");
  ASSERT_TRUE(SaveSettings(path_, Settings()).ok());
  const std::string content = ReadRaw();
  EXPECT_NE(content.find("\"later\": {"), std::string::npos) << content;
  absl::StatusOr<Settings> loaded = LoadSettings(path_);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(loaded->layout, "en-GB");
}

TEST_F(SettingsFileTest, BrokenFileIsAnErrorAndIsReplacedOnSave) {
  for (const char* content :
       {"", "{\"layout\": \"en-", "[]", "null", "{\"layout\": 1}",
        "{\"shift_meta\": \"true\"}", "{\"layout\": \"\xff\"}"}) {
    WriteRaw(content);
    EXPECT_FALSE(LoadSettings(path_).ok()) << content;
  }

  Settings settings;
  settings.shift_left_ctrl = true;
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  absl::StatusOr<Settings> loaded = LoadSettings(path_);
  ASSERT_TRUE(loaded.ok()) << loaded.status();
  EXPECT_EQ(*loaded, settings);
}

TEST_F(SettingsFileTest, ReloadIfChanged) {
  SettingsFile file(path_);
  // No file yet: the defaults, which are not a change.
  EXPECT_FALSE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), Settings());
  EXPECT_FALSE(file.ReloadIfChanged());

  // Each change below also changes the file's size, so that it is seen even
  // where file times are coarse.
  Settings settings;
  settings.prefix_key = "`";
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), settings);
  EXPECT_FALSE(file.ReloadIfChanged());

  settings.layout = "";
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings().layout, "");

  // A broken file, then no file: the defaults.
  WriteRaw("{");
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), Settings());
  ASSERT_TRUE(SaveSettings(path_, settings).ok());
  EXPECT_TRUE(file.ReloadIfChanged());
  fs::remove(path_);
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), Settings());
}

}  // namespace
}  // namespace apl
}  // namespace mozc
