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


#include "mac/apl_key_translator.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace mac {
namespace {

using ::mozc::commands::KeyEvent;
using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::Optional;

// kVK_* virtual key codes.
constexpr uint16_t kKeyA = 0x00;
constexpr uint16_t kKeyE = 0x0E;
constexpr uint16_t kKeyR = 0x0F;
constexpr uint16_t kKeyC = 0x08;
constexpr uint16_t kKey1 = 0x12;
constexpr uint16_t kKeyGrave = 0x32;
constexpr uint16_t kKeyIsoSection = 0x0A;
constexpr uint16_t kKeyBackslash = 0x2A;
constexpr uint16_t kKeyReturn = 0x24;
constexpr uint16_t kKeyLeftArrow = 0x7B;
constexpr uint16_t kKeyCommand = 0x37;
constexpr uint16_t kKeyOption = 0x3A;
constexpr uint16_t kKeyControl = 0x3B;
constexpr uint16_t kKeyRightCommand = 0x36;
constexpr uint16_t kKeyRightOption = 0x3D;
constexpr uint16_t kKeyRightControl = 0x3E;

constexpr uint32_t kRightOption = kMacFlagOption | kMacFlagRightOption;
constexpr uint32_t kLeftOption = kMacFlagOption | kMacFlagLeftOption;
constexpr uint32_t kRightControl = kMacFlagControl | kMacFlagRightControl;
constexpr uint32_t kLeftControl = kMacFlagControl | kMacFlagLeftControl;
constexpr uint32_t kRightCommand = kMacFlagCommand | kMacFlagRightCommand;
constexpr uint32_t kLeftCommand = kMacFlagCommand | kMacFlagLeftCommand;
constexpr uint32_t kShift = kMacFlagShift | kMacFlagLeftShift;

TEST(AplKeyTranslatorTest, DefaultsAreRightOptionAndRightControlOnEnGb) {
  const AplSettings settings;
  EXPECT_EQ(settings.layout, "en-GB");
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightOption, settings), Optional(Eq("∊")));
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightOption | kShift, settings),
              Optional(Eq("⍷")));
  EXPECT_THAT(AplGlyphForKey(kKeyR, kRightControl, settings),
              Optional(Eq("⍴")));
  EXPECT_THAT(AplGlyphForKey(kKeyA, kRightControl, settings),
              Optional(Eq("⍺")));
  EXPECT_THAT(AplGlyphForKey(kKey1, kRightControl | kShift, settings),
              Optional(Eq("⌶")));
  EXPECT_THAT(AplGlyphForKey(kKeyGrave, kRightOption, settings),
              Optional(Eq("⋄")));
  // Caps Lock makes no difference.
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightOption | kMacFlagCapsLock, settings),
              Optional(Eq("∊")));
}

TEST(AplKeyTranslatorTest, LeavesOtherKeysToTheApplication) {
  const AplSettings settings;
  // No modifier, Shift only.
  EXPECT_EQ(AplGlyphForKey(kKeyE, 0, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kShift, settings), std::nullopt);
  // The left keys, and Command on either side.
  EXPECT_EQ(AplGlyphForKey(kKeyE, kLeftOption, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kLeftOption | kShift, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kLeftControl, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyC, kLeftCommand, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyC, kRightCommand, settings), std::nullopt);
  // Modifiers without a side are not APL shift keys.
  EXPECT_EQ(AplGlyphForKey(kKeyE, kMacFlagOption, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kMacFlagControl, settings), std::nullopt);
  // Side bits without the modifier itself.
  EXPECT_EQ(AplGlyphForKey(kKeyE, kMacFlagRightOption, settings),
            std::nullopt);
  // A level without a glyph: R has none with Shift.
  EXPECT_EQ(AplGlyphForKey(kKeyR, kRightOption | kShift, settings),
            std::nullopt);
  // Keys without a glyph.
  EXPECT_EQ(AplGlyphForKey(kKeyReturn, kRightOption, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyLeftArrow, kRightControl, settings),
            std::nullopt);
  // Not a key at all.
  EXPECT_EQ(AplGlyphForKey(0xFFFF, kRightOption, settings), std::nullopt);
}

TEST(AplKeyTranslatorTest, ChordsWithAnotherModifierAreShortcuts) {
  AplSettings settings;
  settings.shift_left_control = true;
  settings.shift_right_command = true;
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption | kLeftOption, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption | kLeftCommand, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption | kRightCommand, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption | kRightControl, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption | kLeftControl, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightControl | kLeftOption, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightControl | kRightCommand, settings),
            std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightCommand | kLeftCommand, settings),
            std::nullopt);
  // Both Control keys are one modifier.
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightControl | kLeftControl, settings),
              Optional(Eq("∊")));
}

TEST(AplKeyTranslatorTest, ShiftKeysCanBeTurnedOnAndOff) {
  AplSettings settings;
  settings.shift_right_option = false;
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption, settings), std::nullopt);
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightControl, settings),
              Optional(Eq("∊")));

  settings = AplSettings();
  settings.shift_right_control = false;
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightControl, settings), std::nullopt);
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightOption, settings), Optional(Eq("∊")));

  settings = AplSettings();
  settings.shift_left_control = true;
  EXPECT_THAT(AplGlyphForKey(kKeyE, kLeftControl, settings), Optional(Eq("∊")));

  settings = AplSettings();
  settings.shift_right_command = true;
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightCommand, settings),
              Optional(Eq("∊")));
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightCommand | kShift, settings),
              Optional(Eq("⍷")));
  EXPECT_EQ(AplGlyphForKey(kKeyE, kLeftCommand, settings), std::nullopt);

  settings = AplSettings();
  settings.shift_right_option = false;
  settings.shift_right_control = false;
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption, settings), std::nullopt);
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightControl, settings), std::nullopt);
}

TEST(AplKeyTranslatorTest, Layouts) {
  AplSettings settings;
  // en-GB: the tacks are on the key left of Z, and the #~ key has nothing.
  EXPECT_THAT(AplGlyphForKey(kKeyIsoSection, kRightOption, settings),
              Optional(Eq("⊢")));
  EXPECT_EQ(AplGlyphForKey(kKeyBackslash, kRightOption, settings),
            std::nullopt);

  settings.layout = "en-US";
  EXPECT_THAT(AplGlyphForKey(kKeyBackslash, kRightOption, settings),
              Optional(Eq("⊢")));
  EXPECT_THAT(AplGlyphForKey(kKeyBackslash, kRightOption | kShift, settings),
              Optional(Eq("⊣")));
  EXPECT_EQ(AplGlyphForKey(kKeyIsoSection, kRightOption, settings),
            std::nullopt);
  EXPECT_THAT(AplGlyphForKey(kKeyE, kRightOption, settings), Optional(Eq("∊")));

  settings.layout = "";
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption, settings), std::nullopt);
  settings.layout = "xx-XX";
  EXPECT_EQ(AplGlyphForKey(kKeyE, kRightOption, settings), std::nullopt);
}

TEST(AplKeyTranslatorTest, KeyEventShape) {
  const AplSettings settings;
  KeyEvent key;
  ASSERT_TRUE(BuildAplKeyEvent(kKeyE, kRightOption | kShift, settings, &key));
  EXPECT_EQ(key.physical_key(), "KeyE");
  EXPECT_FALSE(key.has_key_code());
  EXPECT_FALSE(key.has_special_key());
  EXPECT_THAT(key.modifier_keys(),
              ElementsAre(KeyEvent::SHIFT, KeyEvent::ALT, KeyEvent::RIGHT_ALT));

  ASSERT_TRUE(BuildAplKeyEvent(kKeyR, kRightControl, settings, &key));
  EXPECT_EQ(key.physical_key(), "KeyR");
  EXPECT_THAT(key.modifier_keys(),
              ElementsAre(KeyEvent::CTRL, KeyEvent::RIGHT_CTRL));

  EXPECT_FALSE(BuildAplKeyEvent(kKeyR, kLeftOption, settings, &key));
}

TEST(AplKeyTranslatorTest, ToAplConfig) {
  AplSettings settings;
  settings.layout = "en-US";
  settings.shift_right_option = false;
  settings.shift_left_control = true;
  settings.shift_right_command = true;
  const config::Config::AplConfig config = ToAplConfig(settings);
  EXPECT_EQ(config.layout(), "en-US");
  EXPECT_FALSE(config.shift_altgr());
  EXPECT_TRUE(config.shift_left_ctrl());
  EXPECT_TRUE(config.shift_right_ctrl());
  EXPECT_TRUE(config.shift_meta());
}

TEST(ModifierSideTrackerTest, KeepsSidesTheEventCarries) {
  const ModifierSideTracker tracker;
  EXPECT_EQ(tracker.WithSides(kRightOption), kRightOption);
  EXPECT_EQ(tracker.WithSides(kLeftControl | kShift), kLeftControl | kShift);
  // Side bits of a modifier that is not held are dropped.
  EXPECT_EQ(tracker.WithSides(kMacFlagRightOption | kMacFlagShift),
            kMacFlagShift);
}

TEST(ModifierSideTrackerTest, UnknownSideIsLeft) {
  const ModifierSideTracker tracker;
  EXPECT_EQ(tracker.WithSides(kMacFlagOption), kLeftOption);
  EXPECT_EQ(tracker.WithSides(kMacFlagControl), kLeftControl);
  EXPECT_EQ(tracker.WithSides(kMacFlagCommand), kLeftCommand);
  EXPECT_EQ(tracker.WithSides(0), 0);
}

TEST(ModifierSideTrackerTest, TracksSidesFromKeyCodes) {
  // Events that carry no device-dependent bits.
  ModifierSideTracker tracker;
  tracker.OnFlagsChanged(kKeyRightOption, kMacFlagOption);
  EXPECT_EQ(tracker.WithSides(kMacFlagOption), kRightOption);
  EXPECT_THAT(AplGlyphForKey(kKeyE, tracker.WithSides(kMacFlagOption),
                             AplSettings()),
              Optional(Eq("∊")));
  tracker.OnFlagsChanged(kKeyRightOption, 0);
  EXPECT_EQ(tracker.WithSides(kMacFlagOption), kLeftOption);

  tracker.OnFlagsChanged(kKeyOption, kMacFlagOption);
  EXPECT_EQ(tracker.WithSides(kMacFlagOption), kLeftOption);
  // Both held, then the left one released.
  tracker.OnFlagsChanged(kKeyRightOption, kMacFlagOption);
  EXPECT_EQ(tracker.WithSides(kMacFlagOption),
            kLeftOption | kMacFlagRightOption);
  tracker.OnFlagsChanged(kKeyOption, kMacFlagOption);
  EXPECT_EQ(tracker.WithSides(kMacFlagOption), kRightOption);
  tracker.OnFlagsChanged(kKeyRightOption, 0);

  tracker.OnFlagsChanged(kKeyRightControl, kMacFlagControl);
  EXPECT_EQ(tracker.WithSides(kMacFlagControl), kRightControl);
  tracker.OnFlagsChanged(kKeyRightCommand, kMacFlagControl | kMacFlagCommand);
  EXPECT_EQ(tracker.WithSides(kMacFlagControl | kMacFlagCommand),
            kRightControl | kRightCommand);
  tracker.OnFlagsChanged(kKeyRightControl, kMacFlagCommand);
  tracker.OnFlagsChanged(kKeyControl, kMacFlagCommand | kMacFlagControl);
  EXPECT_EQ(tracker.WithSides(kMacFlagControl | kMacFlagCommand),
            kLeftControl | kRightCommand);
  tracker.OnFlagsChanged(kKeyCommand, kMacFlagCommand | kMacFlagControl);
  EXPECT_EQ(tracker.WithSides(kMacFlagCommand),
            kRightCommand | kMacFlagLeftCommand);

  tracker.Clear();
  EXPECT_EQ(tracker.WithSides(kMacFlagCommand), kLeftCommand);
}

TEST(ModifierSideTrackerTest, PrefersSidesFromFlagsChangedEvents) {
  ModifierSideTracker tracker;
  // A flags-changed event that says which side itself, whatever its key code.
  tracker.OnFlagsChanged(kKeyOption, kRightOption);
  EXPECT_EQ(tracker.WithSides(kMacFlagOption), kRightOption);
  // A missed release is forgotten as soon as the modifier is seen up.
  tracker.OnFlagsChanged(kKeyRightControl, kMacFlagControl);
  tracker.OnFlagsChanged(kKeyA, 0);
  EXPECT_EQ(tracker.WithSides(kMacFlagControl), kLeftControl);
}

}  // namespace
}  // namespace mac
}  // namespace mozc
