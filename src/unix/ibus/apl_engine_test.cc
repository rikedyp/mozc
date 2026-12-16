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

#include <filesystem>

#include "apl/settings.h"
#include "testing/gunit.h"
#include "unix/ibus/ibus_header.h"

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

}  // namespace
}  // namespace ibus
}  // namespace mozc
