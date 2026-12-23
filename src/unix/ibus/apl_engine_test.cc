// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/ibus/apl_engine.h"

#include <sys/wait.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "apl/settings.h"
#include "testing/gunit.h"
#include "unix/ibus/ibus_header.h"
#include "unix/ibus/ibus_wrapper.h"

namespace mozc {
namespace ibus {
namespace {

namespace fs = std::filesystem;

constexpr uint kEvRightCtrl = 97;
constexpr uint kEvR = 19;

class AplEngineTest : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(::testing::TempDir()) /
           ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir_);
    path_ = dir_ / "settings.json";
  }
  void TearDown() override { fs::remove_all(dir_); }

  fs::path dir_;
  fs::path path_;
};

TEST_F(AplEngineTest, FollowsTheSettingsFile) {
  AplEngine engine(path_);
  EXPECT_EQ(engine.core().settings(), apl::Settings());

  apl::Settings settings;
  settings.layout = "en-US";
  settings.shift_meta = true;
  ASSERT_TRUE(apl::SaveSettings(path_, settings).has_value());
  // Not until the engine is enabled or gains focus.
  EXPECT_EQ(engine.core().settings(), apl::Settings());
  engine.FocusIn(nullptr);
  EXPECT_EQ(engine.core().settings(), settings);

  settings.layout = "";
  ASSERT_TRUE(apl::SaveSettings(path_, settings).has_value());
  engine.Enable(nullptr);
  EXPECT_FALSE(engine.core().enabled());

  // Settings that exist when the engine starts apply at once.
  AplEngine second(path_);
  EXPECT_EQ(second.core().settings(), settings);
}

// The cases below never commit, so they need no IBus engine object.
TEST_F(AplEngineTest, PassesThroughWhatTheCoreDoesNotClaim) {
  AplEngine engine(path_);
  EXPECT_FALSE(engine.ProcessKeyEvent(nullptr, IBUS_a, 30, 0));
  EXPECT_FALSE(engine.ProcessKeyEvent(nullptr, IBUS_Control_R, kEvRightCtrl,
                                      0));
  // Right Ctrl + Tab has no glyph.
  EXPECT_FALSE(
      engine.ProcessKeyEvent(nullptr, IBUS_Tab, 15, IBUS_CONTROL_MASK));
}

TEST_F(AplEngineTest, PasswordFieldsGetPlainTyping) {
  AplEngine engine(path_);
  engine.SetContentType(nullptr, IBUS_INPUT_PURPOSE_PASSWORD, 0);
  EXPECT_FALSE(engine.ProcessKeyEvent(nullptr, IBUS_Control_R, kEvRightCtrl,
                                      0));
  EXPECT_FALSE(
      engine.ProcessKeyEvent(nullptr, IBUS_r, kEvR, IBUS_CONTROL_MASK));
}

TEST_F(AplEngineTest, NoLayoutPassesEverythingThrough) {
  apl::Settings settings;
  settings.layout = "";
  ASSERT_TRUE(apl::SaveSettings(path_, settings).has_value());
  AplEngine engine(path_);
  EXPECT_FALSE(engine.ProcessKeyEvent(nullptr, IBUS_Control_R, kEvRightCtrl,
                                      0));
  EXPECT_FALSE(
      engine.ProcessKeyEvent(nullptr, IBUS_r, kEvR, IBUS_CONTROL_MASK));
}

TEST_F(AplEngineTest, PreferencesPropertyStartsTheSetupProgram) {
  std::vector<std::string> spawned;
  AplEngine engine(path_, "/opt/aplime/lib/aplime-setup",
                   [&](const std::vector<std::string>& argv) {
                     spawned.insert(spawned.end(), argv.begin(), argv.end());
                   });

  IBusPropList* properties = engine.properties();
  ASSERT_NE(properties, nullptr);
  IBusProperty* preferences = ibus_prop_list_get(properties, 0);
  ASSERT_NE(preferences, nullptr);
  EXPECT_EQ(ibus_prop_list_get(properties, 1), nullptr);
  EXPECT_STREQ(ibus_property_get_key(preferences), "AplPreferences");
  EXPECT_STREQ(ibus_text_get_text(ibus_property_get_label(preferences)),
               "Preferences…");
  EXPECT_EQ(ibus_property_get_prop_type(preferences), PROP_TYPE_NORMAL);
  EXPECT_TRUE(ibus_property_get_visible(preferences));
  EXPECT_TRUE(ibus_property_get_sensitive(preferences));

  // Focus changes hand the list out again; it stays the same list.
  engine.FocusIn(nullptr);
  engine.Enable(nullptr);
  EXPECT_EQ(engine.properties(), properties);

  engine.PropertyActivate(nullptr, "SomethingElse", PROP_STATE_UNCHECKED);
  engine.PropertyActivate(nullptr, nullptr, PROP_STATE_UNCHECKED);
  EXPECT_TRUE(spawned.empty());
  engine.PropertyActivate(nullptr, "AplPreferences", PROP_STATE_UNCHECKED);
  EXPECT_EQ(spawned, std::vector<std::string>{"/opt/aplime/lib/aplime-setup"});
}

TEST_F(AplEngineTest, NoPreferencesPropertyWithoutSetupProgram) {
  int spawned = 0;
  AplEngine engine(path_, "",
                   [&](const std::vector<std::string>&) { ++spawned; });
  EXPECT_EQ(ibus_prop_list_get(engine.properties(), 0), nullptr);
  engine.PropertyActivate(nullptr, "AplPreferences", PROP_STATE_UNCHECKED);
  EXPECT_EQ(spawned, 0);
}

TEST_F(AplEngineTest, BadSettingsStartTheSetupProgramOnce) {
  using Argv = std::vector<std::string>;
  const Argv report = {"/setup", "--report-error"};
  std::vector<Argv> spawned;
  const auto write = [&](const char* content) {
    fs::create_directories(dir_);
    std::ofstream(path_) << content;
  };

  write(R"({"shift_meta": 1, "shift_right_alt": true})");
  AplEngine engine(path_, "/setup",
                   [&](const Argv& argv) { spawned.push_back(argv); });
  EXPECT_TRUE(spawned.empty());  // Not before the engine is in use.
  engine.Enable(nullptr);
  EXPECT_EQ(spawned, std::vector<Argv>{report});
  EXPECT_TRUE(engine.core().settings().shift_right_alt);
  engine.FocusIn(nullptr);
  engine.Enable(nullptr);
  EXPECT_EQ(spawned.size(), 1);

  // Another bad edit is reported too, even if the settings stay the same.
  write(R"({"shift_meta": "yes", "shift_right_alt": true})");
  engine.FocusIn(nullptr);
  engine.FocusIn(nullptr);
  EXPECT_EQ(spawned, (std::vector<Argv>{report, report}));

  // The preferences show the error themselves.
  write(R"({"shift_meta": [], "shift_right_alt": true})");
  engine.PropertyActivate(nullptr, "AplPreferences", PROP_STATE_UNCHECKED);
  engine.FocusIn(nullptr);
  EXPECT_EQ(spawned, (std::vector<Argv>{report, report, {"/setup"}}));

  // A good file is not reported.
  write(R"({"shift_meta": true})");
  engine.FocusIn(nullptr);
  EXPECT_TRUE(engine.core().settings().shift_meta);
  fs::remove(path_);
  engine.FocusIn(nullptr);
  EXPECT_EQ(spawned.size(), 3);
}

// The real spawn starts the program without waiting for it and does not
// leave it as a child of the engine.
TEST_F(AplEngineTest, SpawnDetachedLeavesNoChild) {
  fs::create_directories(dir_);
  const fs::path marker = dir_ / "started";
  const fs::path script = dir_ / "setup.sh";
  {
    FILE* f = fopen(script.c_str(), "w");
    ASSERT_NE(f, nullptr);
    fprintf(f, "#!/bin/sh\ntouch \"$1\"\n");
    fclose(f);
  }
  fs::permissions(script, fs::perms::owner_all);
  AplEngine::SpawnDetached({script.string(), marker.string()});
  for (int i = 0; i < 200 && !fs::exists(marker); ++i) {
    g_usleep(10000);
  }
  EXPECT_TRUE(fs::exists(marker));
  // No child of this process is left to reap.
  EXPECT_EQ(waitpid(-1, nullptr, WNOHANG), -1);
  AplEngine::SpawnDetached({(dir_ / "missing").string()});  // Only logs.
}

}  // namespace
}  // namespace ibus
}  // namespace mozc
