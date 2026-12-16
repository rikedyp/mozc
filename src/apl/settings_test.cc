// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "apl/settings.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "protocol/config.pb.h"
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
  EXPECT_EQ(settings.prefix_key, "");
}

TEST(SettingsTest, UnsetFieldsKeepTheSettingsDefaults) {
  EXPECT_EQ(SettingsFromConfig(config::Config()), Settings());

  // The proto default of shift_altgr is true (the server's default on
  // master); the core's default is Right Ctrl only.
  config::Config config;
  config.mutable_apl_config()->set_shift_left_ctrl(true);
  const Settings settings = SettingsFromConfig(config);
  EXPECT_EQ(settings.layout, "en-GB");
  EXPECT_FALSE(settings.shift_right_alt);
  EXPECT_TRUE(settings.shift_left_ctrl);
  EXPECT_TRUE(settings.shift_right_ctrl);
}

TEST(SettingsTest, EmptyLayoutIsKept) {
  config::Config config;
  config.mutable_apl_config()->set_layout("");
  EXPECT_EQ(SettingsFromConfig(config).layout, "");
}

TEST(SettingsTest, ConfigRoundTrip) {
  Settings settings;
  settings.layout = "en-US";
  settings.shift_right_alt = true;
  settings.shift_left_ctrl = true;
  settings.shift_right_ctrl = false;
  settings.shift_meta = true;
  settings.prefix_key = "`";
  config::Config config;
  config.set_incognito_mode(true);
  SetSettingsInConfig(settings, &config);
  EXPECT_EQ(SettingsFromConfig(config), settings);
  EXPECT_TRUE(config.incognito_mode());

  // Every field is written, even at its default.
  SetSettingsInConfig(Settings(), &config);
  EXPECT_TRUE(config.apl_config().has_shift_altgr());
  EXPECT_FALSE(config.apl_config().shift_altgr());
  EXPECT_TRUE(config.apl_config().has_prefix_key());
}

class SettingsFileTest : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(::testing::TempDir()) /
           ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir_);
    path_ = dir_ / "profile" / "config1.db";
  }
  void TearDown() override { fs::remove_all(dir_); }

  void WriteRaw(const std::string& content) {
    fs::create_directories(path_.parent_path());
    std::ofstream(path_, std::ios::binary) << content;
  }

  fs::path dir_;
  fs::path path_;
};

TEST_F(SettingsFileTest, MissingFileGivesDefaults) {
  absl::StatusOr<Settings> settings = LoadSettings(path_);
  ASSERT_TRUE(settings.ok()) << settings.status();
  EXPECT_EQ(*settings, Settings());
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

TEST_F(SettingsFileTest, SaveKeepsOtherFields) {
  config::Config config;
  config.set_incognito_mode(true);
  config.mutable_apl_config()->set_layout("en-US");
  WriteRaw(config.SerializeAsString());

  ASSERT_TRUE(SaveSettings(path_, Settings()).ok());

  std::ifstream in(path_, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  config::Config saved;
  ASSERT_TRUE(saved.ParseFromString(content));
  EXPECT_TRUE(saved.incognito_mode());
  EXPECT_EQ(saved.apl_config().layout(), "en-GB");
}

TEST_F(SettingsFileTest, BrokenFileIsAnErrorAndIsReplacedOnSave) {
  // A length-delimited field that claims more bytes than there are.
  WriteRaw(std::string("\x0a\x05" "ab", 4));
  EXPECT_FALSE(LoadSettings(path_).ok());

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
  WriteRaw("\x0a\x05");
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
