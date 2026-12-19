// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/core.h"

#include <cstdint>

#include "absl/strings/string_view.h"
#include "apl/settings.h"
#include "testing/gunit.h"

namespace mozc {
namespace apl {
namespace {

// AltGr, as every frontend reports it (the Windows frontend drops the fake
// left Ctrl that Windows adds).
constexpr uint32_t kAltGr = kRightAlt;

Action Press(Core& core, absl::string_view code, uint32_t modifiers) {
  return core.HandleKey(KeyInput{.code = code, .modifiers = modifiers});
}

Action Commit(absl::string_view text) { return Action::Commit(text); }
const Action kPass = Action::PassThrough();

Settings ShiftKeys(bool right_alt, bool left_ctrl, bool right_ctrl,
                   bool meta = false) {
  Settings settings;
  settings.shift_right_alt = right_alt;
  settings.shift_left_ctrl = left_ctrl;
  settings.shift_right_ctrl = right_ctrl;
  settings.shift_meta = meta;
  return settings;
}

TEST(CoreTest, DefaultIsEnGbWithRightCtrl) {
  Core core;
  EXPECT_TRUE(core.enabled());
  EXPECT_EQ(core.settings().layout, "en-GB");
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyC", kRightCtrl), Commit("∩"));
  EXPECT_EQ(Press(core, "KeyE", kRightCtrl | kShift), Commit("⍷"));
  EXPECT_EQ(Press(core, "Digit4", kRightCtrl), Commit("≤"));
  EXPECT_EQ(Press(core, "Digit4", kRightCtrl | kShift), Commit("⍋"));
  EXPECT_EQ(Press(core, "Backquote", kRightCtrl), Commit("⋄"));
  // Right Alt is off by default; Left Ctrl stays a shortcut.
  EXPECT_EQ(Press(core, "KeyR", kAltGr), kPass);
  EXPECT_EQ(Press(core, "KeyR", kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyC", kLeftCtrl), kPass);
}

TEST(CoreTest, PlainTypingPassesThrough) {
  Core core(ShiftKeys(true, true, true, true));
  EXPECT_EQ(Press(core, "KeyA", 0), kPass);
  EXPECT_EQ(Press(core, "KeyA", kShift), kPass);
  EXPECT_EQ(Press(core, "Space", 0), kPass);
  EXPECT_EQ(Press(core, "Digit2", kShift), kPass);
}

TEST(CoreTest, RightAlt) {
  Core core(ShiftKeys(true, false, false));
  EXPECT_EQ(Press(core, "KeyR", kRightAlt), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyE", kRightAlt | kShift), Commit("⍷"));
  // The "side unknown" bit adds nothing once the side is known.
  EXPECT_EQ(Press(core, "KeyR", kAlt | kRightAlt), Commit("⍴"));
  // Left Alt, alone or with Right Alt, is a shortcut; so is Right Alt with
  // Ctrl or Meta.
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt | kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kLeftAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kCtrl | kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftMeta | kRightAlt), kPass);
  // Right Ctrl is not on.
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);
}

TEST(CoreTest, LeftAlt) {
  Settings settings = ShiftKeys(false, false, false);
  settings.shift_left_alt = true;
  Core core(settings);
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyE", kLeftAlt | kShift), Commit("⍷"));
  EXPECT_EQ(Press(core, "KeyR", kAlt | kLeftAlt), Commit("⍴"));
  // Right Alt is not on; both Alt keys, an Alt of unknown side, and Left Alt
  // with Ctrl or Meta are shortcuts.
  EXPECT_EQ(Press(core, "KeyR", kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt | kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kLeftAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftMeta | kLeftAlt), kPass);

  // With both on, either Alt key works, but not the two together.
  settings.shift_right_alt = true;
  core.SetSettings(settings);
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kRightAlt), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt | kRightAlt), kPass);
}

TEST(CoreTest, CapsLock) {
  Settings settings = ShiftKeys(false, false, false);
  // Off by default.
  Core off(settings);
  EXPECT_EQ(Press(off, "KeyR", kCapsLock), kPass);
  settings.shift_caps_lock = true;
  Core core(settings);
  EXPECT_EQ(Press(core, "KeyR", kCapsLock), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyE", kCapsLock | kShift), Commit("⍷"));
  EXPECT_EQ(Press(core, "KeyR", 0), kPass);
  // With Ctrl, Alt or Meta, the chord is a shortcut.
  EXPECT_EQ(Press(core, "KeyR", kCapsLock | kLeftCtrl), kPass);
  EXPECT_EQ(Press(core, "KeyR", kCapsLock | kRightCtrl), kPass);
  EXPECT_EQ(Press(core, "KeyR", kCapsLock | kLeftAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kCapsLock | kMeta), kPass);

  // Holding Caps Lock does not get in the way of another shift key.
  settings.shift_caps_lock = false;
  settings.shift_right_ctrl = true;
  core.SetSettings(settings);
  EXPECT_EQ(Press(core, "KeyR", kCapsLock | kRightCtrl), Commit("⍴"));
}

TEST(CoreTest, LeftCtrlOnly) {
  Core core(ShiftKeys(false, true, false));
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyE", kLeftCtrl | kShift), Commit("⍷"));
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kRightCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);
  EXPECT_EQ(Press(core, "KeyR", kAltGr), kPass);
  // Ctrl with Alt or Meta is a shortcut.
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kLeftAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kRightAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kLeftMeta), kPass);
}

TEST(CoreTest, AllOfRightAltAndBothCtrls) {
  Core core(ShiftKeys(true, true, true));
  EXPECT_EQ(Press(core, "KeyR", kAltGr), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl | kLeftAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftAlt), kPass);
}

TEST(CoreTest, NoShiftKeyEnabled) {
  Core core(ShiftKeys(false, false, false));
  EXPECT_TRUE(core.enabled());
  EXPECT_EQ(Press(core, "KeyR", kAltGr), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl), kPass);
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);
}

TEST(CoreTest, ModifiersWithoutSideNeverCount) {
  Core core(ShiftKeys(true, true, true, true));
  EXPECT_EQ(Press(core, "KeyR", kCtrl), kPass);
  EXPECT_EQ(Press(core, "KeyR", kCtrl | kAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kAlt), kPass);
  // ...but they still make a chord a shortcut.
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl | kAlt), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftMeta | kCtrl), kPass);
}

TEST(CoreTest, Meta) {
  Core core(ShiftKeys(false, false, false, true));
  EXPECT_EQ(Press(core, "KeyR", kLeftMeta), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyE", kRightMeta | kShift), Commit("⍷"));
  EXPECT_EQ(Press(core, "KeyR", kMeta), Commit("⍴"));
  // Meta with Ctrl or Alt is left to the desktop or the application.
  EXPECT_EQ(Press(core, "KeyR", kLeftMeta | kLeftCtrl), kPass);
  EXPECT_EQ(Press(core, "KeyR", kLeftMeta | kLeftAlt), kPass);
  // A key without a glyph falls through, e.g. Meta+Space.
  EXPECT_EQ(Press(core, "Space", kLeftMeta), kPass);
  // The other shift keys stay off.
  EXPECT_EQ(Press(core, "KeyR", kAltGr), kPass);
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);

  // Off by default.
  Core defaults;
  EXPECT_EQ(Press(defaults, "KeyR", kLeftMeta), kPass);
}

TEST(CoreTest, KeyOrLevelWithoutGlyphPassesThrough) {
  Core core;
  // The UK "#~" key has no glyph, so Right Ctrl+# keeps its normal meaning.
  EXPECT_EQ(Press(core, "Backslash", kRightCtrl), kPass);
  // KeyX has no second-level glyph.
  EXPECT_EQ(Press(core, "KeyX", kRightCtrl), Commit("⊃"));
  EXPECT_EQ(Press(core, "KeyX", kRightCtrl | kShift), kPass);
  // Keys outside the layout.
  EXPECT_EQ(Press(core, "Space", kRightCtrl), kPass);
  EXPECT_EQ(Press(core, "Tab", kRightCtrl), kPass);
  EXPECT_EQ(Press(core, "Numpad4", kRightCtrl), kPass);
}

TEST(CoreTest, UnknownPhysicalKeyPassesThrough) {
  Core core;
  // Injected input, or a frontend that cannot tell the physical key.
  EXPECT_EQ(Press(core, "", kRightCtrl), kPass);
  EXPECT_EQ(Press(core, "NotAKey", kRightCtrl), kPass);
}

// On master, with no layout set, Right Alt and Right Ctrl chords were
// consumed and nothing was typed. Without a layout every key passes through.
TEST(CoreTest, NoLayoutPassesEverythingThrough) {
  for (const absl::string_view layout : {"", "xx-XX", "en-gb"}) {
    SCOPED_TRACE(layout);
    Settings settings = ShiftKeys(true, true, true, true);
    settings.layout = layout;
    Core core(settings);
    EXPECT_FALSE(core.enabled());
    EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);
    EXPECT_EQ(Press(core, "KeyR", kAltGr), kPass);
    EXPECT_EQ(Press(core, "KeyR", kLeftMeta), kPass);
    EXPECT_EQ(Press(core, "KeyA", 0), kPass);
  }
}

TEST(CoreTest, EnUs) {
  Settings settings;
  settings.layout = "en-US";
  Core core(settings);
  EXPECT_TRUE(core.enabled());
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyE", kRightCtrl | kShift), Commit("⍷"));
}

TEST(CoreTest, SetSettings) {
  Core core;
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl), kPass);
  core.SetSettings(ShiftKeys(false, true, false));
  EXPECT_EQ(Press(core, "KeyR", kLeftCtrl), Commit("⍴"));
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);

  Settings off;
  off.layout = "";
  core.SetSettings(off);
  EXPECT_FALSE(core.enabled());
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), kPass);

  core.SetSettings(Settings());
  EXPECT_TRUE(core.enabled());
  EXPECT_EQ(Press(core, "KeyR", kRightCtrl), Commit("⍴"));
}

TEST(IsAplShiftHeldTest, DoesNotDependOnTheKey) {
  EXPECT_TRUE(IsAplShiftHeld(kRightCtrl, Settings()));
  EXPECT_TRUE(IsAplShiftHeld(kRightCtrl | kShift, Settings()));
  EXPECT_FALSE(IsAplShiftHeld(kLeftCtrl, Settings()));
  EXPECT_FALSE(IsAplShiftHeld(0, Settings()));
}

}  // namespace
}  // namespace apl
}  // namespace mozc
