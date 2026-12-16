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

#include "unix/ibus/apl_engine.h"

#include <sys/wait.h>

#include <cstdio>
#include <filesystem>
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
    path_ = dir_ / "config1.db";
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
  ASSERT_TRUE(apl::SaveSettings(path_, settings).ok());
  // Not until the engine is enabled or gains focus.
  EXPECT_EQ(engine.core().settings(), apl::Settings());
  engine.FocusIn(nullptr);
  EXPECT_EQ(engine.core().settings(), settings);

  settings.layout = "";
  ASSERT_TRUE(apl::SaveSettings(path_, settings).ok());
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
  ASSERT_TRUE(apl::SaveSettings(path_, settings).ok());
  AplEngine engine(path_);
  EXPECT_FALSE(engine.ProcessKeyEvent(nullptr, IBUS_Control_R, kEvRightCtrl,
                                      0));
  EXPECT_FALSE(
      engine.ProcessKeyEvent(nullptr, IBUS_r, kEvR, IBUS_CONTROL_MASK));
}

TEST_F(AplEngineTest, PreferencesPropertyStartsTheSetupProgram) {
  std::vector<std::string> spawned;
  AplEngine engine(path_, "/opt/aplime/lib/aplime-setup",
                   [&](const std::string& path) { spawned.push_back(path); });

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
  AplEngine engine(path_, "", [&](const std::string&) { ++spawned; });
  EXPECT_EQ(ibus_prop_list_get(engine.properties(), 0), nullptr);
  engine.PropertyActivate(nullptr, "AplPreferences", PROP_STATE_UNCHECKED);
  EXPECT_EQ(spawned, 0);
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
    fprintf(f, "#!/bin/sh\ntouch '%s'\n", marker.c_str());
    fclose(f);
  }
  fs::permissions(script, fs::perms::owner_all);
  AplEngine::SpawnDetached(script.string());
  for (int i = 0; i < 200 && !fs::exists(marker); ++i) {
    g_usleep(10000);
  }
  EXPECT_TRUE(fs::exists(marker));
  // No child of this process is left to reap.
  EXPECT_EQ(waitpid(-1, nullptr, WNOHANG), -1);
  AplEngine::SpawnDetached((dir_ / "missing").string());  // Only logs.
}

}  // namespace
}  // namespace ibus
}  // namespace mozc
