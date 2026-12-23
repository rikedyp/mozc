// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/settings.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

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
  const LoadedSettings settings = LoadSettings(path_);
  EXPECT_EQ(settings.error, "");
  EXPECT_EQ(settings.settings, Settings());
}

TEST_F(SettingsFileTest, MissingKeysKeepTheirDefaults) {
  WriteRaw("{}");
  LoadedSettings settings = LoadSettings(path_);
  EXPECT_EQ(settings.error, "");
  EXPECT_EQ(settings.settings, Settings());

  WriteRaw(R"({"shift_left_ctrl": true})");
  settings = LoadSettings(path_);
  EXPECT_EQ(settings.error, "");
  EXPECT_EQ(settings.settings.layout, "en-GB");
  EXPECT_FALSE(settings.settings.shift_right_alt);
  EXPECT_TRUE(settings.settings.shift_left_ctrl);
  EXPECT_TRUE(settings.settings.shift_right_ctrl);
}

TEST_F(SettingsFileTest, EmptyLayoutIsKept) {
  WriteRaw(R"({"layout": ""})");
  const LoadedSettings settings = LoadSettings(path_);
  EXPECT_EQ(settings.error, "");
  EXPECT_EQ(settings.settings.layout, "");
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
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  const LoadedSettings loaded = LoadSettings(path_);
  EXPECT_EQ(loaded.error, "");
  EXPECT_EQ(loaded.settings, settings);
}

// The file format: other programs may read and write it.
TEST_F(SettingsFileTest, SaveWritesEverySetting) {
  ASSERT_TRUE(SaveSettings(path_, Settings()).has_value());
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
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  const LoadedSettings loaded = LoadSettings(path_);
  EXPECT_EQ(loaded.error, "");
  EXPECT_EQ(loaded.settings.prefix_key, "\uFFFD");
}

TEST_F(SettingsFileTest, SaveCreatesTheDirectoryAndLoadReadsItBack) {
  Settings settings;
  settings.layout = "en-US";
  settings.shift_meta = true;
  settings.prefix_key = "`";
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  EXPECT_TRUE(fs::exists(path_));
  EXPECT_FALSE(fs::exists(fs::path(path_) += ".tmp"));
#ifndef _WIN32
  EXPECT_EQ(fs::status(path_.parent_path()).permissions() & fs::perms::all,
            fs::perms::owner_all);
#endif  // _WIN32

  const LoadedSettings loaded = LoadSettings(path_);
  EXPECT_EQ(loaded.error, "");
  EXPECT_EQ(loaded.settings, settings);
}

TEST_F(SettingsFileTest, SaveKeepsOtherKeys) {
  WriteRaw(R"({"later": {"a": [1, null]}, "layout": "en-US"})");
  ASSERT_TRUE(SaveSettings(path_, Settings()).has_value());
  const std::string content = ReadRaw();
  EXPECT_NE(content.find("\"later\": {"), std::string::npos) << content;
  const LoadedSettings loaded = LoadSettings(path_);
  EXPECT_EQ(loaded.error, "");
  EXPECT_EQ(loaded.settings.layout, "en-GB");
}

TEST_F(SettingsFileTest, BadValuesDoNotAffectTheOthers) {
  WriteRaw(R"({"layout": 1, "prefix_key": "`", "shift_right_ctrl": 0,
               "shift_meta": true, "shift_left_alt": null, "later": 2})");
  const LoadedSettings loaded = LoadSettings(path_);
  Settings settings;  // The defaults for the bad values.
  settings.prefix_key = "`";
  settings.shift_meta = true;
  EXPECT_EQ(loaded.settings, settings);
  EXPECT_TRUE(loaded.error.ends_with(
      "settings.json: \"layout\" is not a string, "
      "\"shift_left_alt\" is not true or false, "
      "\"shift_right_ctrl\" is not true or false"))
      << loaded.error;

  // Saving what was loaded repairs the file and keeps the rest.
  ASSERT_TRUE(SaveSettings(path_, loaded.settings).has_value());
  const LoadedSettings saved = LoadSettings(path_);
  EXPECT_EQ(saved.error, "");
  EXPECT_EQ(saved.settings, settings);
  EXPECT_NE(ReadRaw().find("\"later\": 2"), std::string::npos) << ReadRaw();
}

TEST_F(SettingsFileTest, BrokenFileIsAnErrorAndIsReplacedOnSave) {
  for (const char* content : {"", "{\"layout\": \"en-", "[]", "null",
                              "{\"layout\": \"\xff\"}"}) {
    WriteRaw(content);
    const LoadedSettings loaded = LoadSettings(path_);
    EXPECT_NE(loaded.error, "") << content;
    EXPECT_EQ(loaded.settings, Settings()) << content;
  }

  Settings settings;
  settings.shift_left_ctrl = true;
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  const LoadedSettings loaded = LoadSettings(path_);
  EXPECT_EQ(loaded.error, "");
  EXPECT_EQ(loaded.settings, settings);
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
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), settings);
  EXPECT_FALSE(file.ReloadIfChanged());

  settings.layout = "";
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings().layout, "");

  // A broken file, then no file: the defaults.
  WriteRaw("{");
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), Settings());
  ASSERT_TRUE(SaveSettings(path_, settings).has_value());
  EXPECT_TRUE(file.ReloadIfChanged());
  fs::remove(path_);
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.settings(), Settings());
}

TEST_F(SettingsFileTest, TakeErrorOncePerChange) {
  SettingsFile file(path_);
  file.ReloadIfChanged();
  EXPECT_EQ(file.TakeError(), "");  // No file.

  WriteRaw(R"({"shift_meta": 1})");
  // The bad value has its default, so the settings are the same as before.
  EXPECT_FALSE(file.ReloadIfChanged());
  EXPECT_NE(file.TakeError(), "");
  EXPECT_EQ(file.TakeError(), "");
  EXPECT_FALSE(file.ReloadIfChanged());
  EXPECT_EQ(file.TakeError(), "");

  // Another bad version is another error.
  WriteRaw(R"({"shift_meta": "yes"})");
  file.ReloadIfChanged();
  EXPECT_NE(file.TakeError(), "");

  // An error that nobody took is gone once the file is fine.
  WriteRaw(R"({"shift_meta": 1, "layout": ""})");
  EXPECT_TRUE(file.ReloadIfChanged());
  WriteRaw(R"({"shift_meta": true})");
  EXPECT_TRUE(file.ReloadIfChanged());
  EXPECT_EQ(file.TakeError(), "");
}

}  // namespace
}  // namespace apl
}  // namespace mozc
