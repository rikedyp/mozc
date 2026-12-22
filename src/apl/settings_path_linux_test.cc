// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdlib>
#include <filesystem>

#include "apl/settings_path.h"
#include "testing/gunit.h"

namespace mozc {
namespace apl {
namespace {

namespace fs = std::filesystem;

class SettingsPathTest : public ::testing::Test {
 protected:
  void SetUp() override {
    home_ = fs::path(::testing::TempDir()) / "settings_path_test_home";
    fs::remove_all(home_);
    fs::create_directories(home_);
    ::setenv("HOME", home_.c_str(), 1);
    ::unsetenv("XDG_CONFIG_HOME");
  }
  void TearDown() override { fs::remove_all(home_); }

  fs::path home_;
};

TEST_F(SettingsPathTest, DotConfigByDefault) {
  EXPECT_EQ(DefaultSettingsPath(), home_ / ".config/aplime/settings.json");
  // Finding the path creates nothing.
  EXPECT_TRUE(fs::is_empty(home_));
}

TEST_F(SettingsPathTest, XdgConfigHome) {
  ::setenv("XDG_CONFIG_HOME", "/elsewhere", 1);
  EXPECT_EQ(DefaultSettingsPath(), "/elsewhere/aplime/settings.json");
  ::setenv("XDG_CONFIG_HOME", "", 1);
  EXPECT_EQ(DefaultSettingsPath(), home_ / ".config/aplime/settings.json");
}

TEST_F(SettingsPathTest, ExistingDotDirectoryWins) {
  ::setenv("XDG_CONFIG_HOME", "/elsewhere", 1);
  fs::create_directories(home_ / ".aplime");
  EXPECT_EQ(DefaultSettingsPath(), home_ / ".aplime/settings.json");
}

TEST_F(SettingsPathTest, NoHome) {
  ::unsetenv("HOME");
  const fs::path path = DefaultSettingsPath();
  // Empty only if the account has no home directory either.
  if (!path.empty()) {
    EXPECT_TRUE(path.is_absolute()) << path;
    EXPECT_TRUE(path.native().ends_with("/.aplime/settings.json")) << path;
  }
}

}  // namespace
}  // namespace apl
}  // namespace mozc
