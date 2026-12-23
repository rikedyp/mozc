// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The key translation and the APL core together, as the input method runs
// them, with the settings file.

#include "mac/apl_key_handler.h"

#include <cstdint>
#include <filesystem>
#include <fstream>

#include "apl/core.h"
#include "apl/settings.h"
#include "mac/apl_key_translator.h"
#include "testing/gunit.h"

namespace mozc {
namespace mac {
namespace {

namespace fs = std::filesystem;

// kVK_* codes from <HIToolbox/Events.h>.
constexpr uint16_t kVkA = 0x00;
constexpr uint16_t kVkE = 0x0E;
constexpr uint16_t kVkR = 0x0F;
constexpr uint16_t kVk2 = 0x13;
constexpr uint16_t kVkTab = 0x30;
constexpr uint16_t kVkGrave = 0x32;
constexpr uint16_t kVkRightControl = 0x3E;

constexpr uint32_t kRightControl = kMacFlagControl | kMacFlagRightControl;
constexpr uint32_t kLeftControl = kMacFlagControl | kMacFlagLeftControl;
constexpr uint32_t kRightOption = kMacFlagOption | kMacFlagRightOption;
constexpr uint32_t kLeftOption = kMacFlagOption | kMacFlagLeftOption;
constexpr uint32_t kRightCommand = kMacFlagCommand | kMacFlagRightCommand;
constexpr uint32_t kLeftCommand = kMacFlagCommand | kMacFlagLeftCommand;
constexpr uint32_t kLeftShift = kMacFlagShift | kMacFlagLeftShift;

apl::Action Commit(const char* text) { return apl::Action::Commit(text); }
apl::Action PassThrough() { return apl::Action::PassThrough(); }

class AplKeyHandlerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(::testing::TempDir()) /
           ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir_);
    path_ = dir_ / "settings.json";
  }
  void TearDown() override { fs::remove_all(dir_); }

  void Save(const apl::Settings& settings) {
    ASSERT_TRUE(apl::SaveSettings(path_, settings).has_value());
  }

  fs::path dir_;
  fs::path path_;
};

TEST_F(AplKeyHandlerTest, DefaultSettingsRightControlEnGb) {
  AplKeyHandler handler(path_);
  EXPECT_EQ(handler.core().settings(), apl::Settings());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightControl, "\x12"), Commit("⍴"));
  EXPECT_EQ(handler.OnKeyDown(kVkE, kRightControl | kLeftShift, "\x05"),
            Commit("⍷"));
  EXPECT_EQ(handler.OnKeyDown(kVkE, kRightControl, "\x05"), Commit("∊"));
  EXPECT_EQ(handler.OnKeyDown(kVk2, kRightControl, ""), Commit("¯"));
  EXPECT_EQ(handler.OnKeyDown(kVkGrave, kRightControl, ""), Commit("⋄"));
}

TEST_F(AplKeyHandlerTest, PlainTypingPassesThrough) {
  AplKeyHandler handler(path_);
  EXPECT_EQ(handler.OnKeyDown(kVkR, 0, "r"), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVk2, kLeftShift, "\""), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkA, kMacFlagCapsLock, "A"), PassThrough());
}

TEST_F(AplKeyHandlerTest, ShortcutsPassThrough) {
  AplKeyHandler handler(path_);
  // Left Control is not a shift key by default.
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftControl, ""), PassThrough());
  // Command+R, Option+R.
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftCommand, "r"), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightOption, "®"), PassThrough());
  // Right Control with Command or Option is a shortcut.
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightControl | kLeftCommand, ""),
            PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightControl | kLeftOption, ""),
            PassThrough());
  // A key without a glyph.
  EXPECT_EQ(handler.OnKeyDown(kVkTab, kRightControl, "\t"), PassThrough());
}

TEST_F(AplKeyHandlerTest, ControlOfUnknownSideIsNotAShiftKey) {
  AplKeyHandler handler(path_);
  EXPECT_EQ(handler.OnKeyDown(kVkR, kMacFlagControl, ""), PassThrough());
  // Unless the flags-changed event of Right Control was seen.
  handler.OnFlagsChanged(kVkRightControl, kMacFlagControl);
  EXPECT_EQ(handler.OnKeyDown(kVkR, kMacFlagControl, ""), Commit("⍴"));
  // Activation forgets it: the key may have been released elsewhere.
  handler.Activate();
  EXPECT_EQ(handler.OnKeyDown(kVkR, kMacFlagControl, ""), PassThrough());
}

TEST_F(AplKeyHandlerTest, LeftOptionAndCapsLock) {
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_left_alt = true;
  // Has no effect on macOS: with the lock on, plain typing stays plain.
  settings.shift_caps_lock = true;
  Save(settings);
  AplKeyHandler handler(path_);
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftOption, "®"), Commit("⍴"));
  EXPECT_EQ(handler.OnKeyDown(kVkE, kLeftOption | kLeftShift, "´"),
            Commit("⍷"));
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightOption, "®"), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftOption | kRightOption, "®"),
            PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftOption | kLeftCommand, "®"),
            PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kMacFlagCapsLock, "R"), PassThrough());
}

TEST_F(AplKeyHandlerTest, OtherShiftKeys) {
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_right_alt = true;
  settings.shift_left_ctrl = true;
  Save(settings);
  AplKeyHandler handler(path_);
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightControl, ""), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightOption, "®"), Commit("⍴"));
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftOption, "®"), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftControl, ""), Commit("⍴"));

  settings.shift_right_alt = false;
  settings.shift_left_ctrl = false;
  settings.shift_meta = true;
  Save(settings);
  handler.Activate();
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightCommand, "r"), Commit("⍴"));
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftCommand, "r"), Commit("⍴"));
  EXPECT_EQ(handler.OnKeyDown(kVkR, kLeftCommand | kLeftShift, "R"),
            PassThrough());  // KeyR has no glyph at the APL shift level.
  EXPECT_EQ(handler.OnKeyDown(kVkE, kLeftCommand | kLeftShift, "E"),
            Commit("⍷"));
}

TEST_F(AplKeyHandlerTest, FollowsTheSettingsFileOnActivation) {
  AplKeyHandler handler(path_);
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_right_alt = true;
  Save(settings);
  // Not until the input method is activated again.
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightControl, ""), Commit("⍴"));
  handler.Activate();
  EXPECT_EQ(handler.core().settings(), settings);
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightControl, ""), PassThrough());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightOption, ""), Commit("⍴"));

  // No layout: everything passes through.
  settings.layout = "";
  Save(settings);
  handler.Activate();
  EXPECT_FALSE(handler.core().enabled());
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightOption, ""), PassThrough());

  // Settings that exist when the handler starts apply at once.
  settings.layout = "en-US";
  Save(settings);
  AplKeyHandler second(path_);
  EXPECT_EQ(second.core().settings(), settings);
  EXPECT_EQ(second.OnKeyDown(kVkR, kRightOption, ""), Commit("⍴"));
}

TEST_F(AplKeyHandlerTest, ReportsBadSettingsOnce) {
  fs::create_directories(dir_);
  std::ofstream(path_) << R"({"shift_meta": 1, "shift_right_alt": true})";
  AplKeyHandler handler(path_);
  handler.Activate();
  EXPECT_NE(handler.TakeSettingsError(), "");
  handler.Activate();
  EXPECT_EQ(handler.TakeSettingsError(), "");
  // The good setting applies.
  EXPECT_EQ(handler.OnKeyDown(kVkR, kRightOption, ""), Commit("⍴"));
}

TEST_F(AplKeyHandlerTest, DeactivateForgetsTheSides) {
  AplKeyHandler handler(path_);
  handler.OnFlagsChanged(kVkRightControl, kMacFlagControl);
  handler.Deactivate();
  EXPECT_EQ(handler.OnKeyDown(kVkR, kMacFlagControl, ""), PassThrough());
}

}  // namespace
}  // namespace mac
}  // namespace mozc
