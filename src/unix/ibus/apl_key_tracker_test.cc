// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/ibus/apl_key_tracker.h"

#include <cstdint>
#include <string>

#include "apl/core.h"
#include "apl/settings.h"
#include "testing/gunit.h"
#include "unix/ibus/ibus_header.h"

namespace mozc {
namespace ibus {
namespace {

// IBus keycodes are evdev codes.
constexpr uint kEvRightAlt = 100;
constexpr uint kEvLeftAlt = 56;
constexpr uint kEvLeftShift = 42;
constexpr uint kEvCapsLock = 58;
constexpr uint kEvLeftCtrl = 29;
constexpr uint kEvRightCtrl = 97;
constexpr uint kEvLeftMeta = 125;
constexpr uint kEvE = 18;
constexpr uint kEvR = 19;
constexpr uint kEvTab = 15;
constexpr uint kKeysymSmallElementOf = 0x0100220A;  // U+220A

class AplKeyTrackerTest : public ::testing::Test {
 protected:
  // Sends a modifier key press or release; it never gives a KeyInput.
  void Modifier(uint keyval, uint keycode, uint state) {
    apl::KeyInput input;
    EXPECT_FALSE(tracker_.Translate(keyval, keycode, state, &input));
  }

  // Sends a key press and returns its modifiers, or -1 if it gave no
  // KeyInput.
  int64_t Press(uint keyval, uint keycode, uint state) {
    apl::KeyInput input;
    if (!tracker_.Translate(keyval, keycode, state, &input)) {
      return -1;
    }
    last_code_ = std::string(input.code);
    return input.modifiers;
  }

  AplKeyTracker tracker_;
  std::string last_code_;
};

TEST_F(AplKeyTrackerTest, RightAltAsAltGr) {
  // A layout where Right Alt is the level-3 shift (gb, or us with
  // lv3:ralt_switch): the key is ISO_Level3_Shift and sets Mod5.
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt, 0);
  // The layout turns AltGr+E into a non-ASCII keysym; only the position
  // matters.
  EXPECT_EQ(Press(kKeysymSmallElementOf, kEvE, IBUS_MOD5_MASK),
            apl::kRightAlt);
  EXPECT_EQ(last_code_, "KeyE");
  // The release is not a key press.
  EXPECT_EQ(Press(kKeysymSmallElementOf, kEvE,
                  IBUS_MOD5_MASK | IBUS_RELEASE_MASK),
            -1);
  // Still held: a second key works without pressing Right Alt again.
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD5_MASK), apl::kRightAlt);
  EXPECT_EQ(last_code_, "KeyR");
  // After the release, keys are ordinary again.
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt,
           IBUS_MOD5_MASK | IBUS_RELEASE_MASK);
  EXPECT_EQ(Press(IBUS_r, kEvR, 0), 0);
}

TEST_F(AplKeyTrackerTest, RightAltAsPlainAlt) {
  // A layout where Right Alt is an ordinary Alt (stock us): Alt_R, Mod1.
  Modifier(IBUS_Alt_R, kEvRightAlt, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD1_MASK), apl::kRightAlt);
}

TEST_F(AplKeyTrackerTest, Shift) {
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt, 0);
  // Pressing Shift itself is not a key press for the core.
  Modifier(IBUS_Shift_L, kEvLeftShift, IBUS_MOD5_MASK);
  EXPECT_EQ(Press(IBUS_R, kEvR, IBUS_MOD5_MASK | IBUS_SHIFT_MASK),
            apl::kRightAlt | apl::kShift);
}

TEST_F(AplKeyTrackerTest, Sides) {
  Modifier(IBUS_Alt_L, kEvLeftAlt, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD1_MASK), apl::kLeftAlt);
  Modifier(IBUS_Alt_L, kEvLeftAlt, IBUS_MOD1_MASK | IBUS_RELEASE_MASK);

  Modifier(IBUS_Control_L, kEvLeftCtrl, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_CONTROL_MASK), apl::kLeftCtrl);
  Modifier(IBUS_Control_R, kEvRightCtrl, IBUS_CONTROL_MASK);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_CONTROL_MASK),
            apl::kLeftCtrl | apl::kRightCtrl);
  Modifier(IBUS_Control_L, kEvLeftCtrl, IBUS_CONTROL_MASK | IBUS_RELEASE_MASK);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_CONTROL_MASK), apl::kRightCtrl);
  Modifier(IBUS_Control_R, kEvRightCtrl,
           IBUS_CONTROL_MASK | IBUS_RELEASE_MASK);

  Modifier(IBUS_Super_L, kEvLeftMeta, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_SUPER_MASK | IBUS_MOD4_MASK),
            apl::kLeftMeta);
}

TEST_F(AplKeyTrackerTest, ModifiersWithoutATrackedKey) {
  // Held before the focus came here, or produced by another key.
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_CONTROL_MASK), apl::kCtrl);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD5_MASK), apl::kAlt);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_SUPER_MASK), apl::kMeta);
  // With Right Alt held: Ctrl and Super make the chord a shortcut.
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD5_MASK | IBUS_CONTROL_MASK),
            apl::kRightAlt | apl::kCtrl);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD5_MASK | IBUS_MOD4_MASK),
            apl::kRightAlt | apl::kMeta);
}

TEST_F(AplKeyTrackerTest, MissedReleaseDoesNotStick) {
  // The release was missed: the next key has neither Mod1 nor Mod5, so Right
  // Alt is dropped...
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, 0), 0);
  // ... and stays dropped even if a later key has Mod1 from the left Alt.
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD1_MASK), apl::kAlt);

  // Clear() drops it explicitly.
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt, 0);
  tracker_.Clear();
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_MOD5_MASK), apl::kAlt);
}

TEST_F(AplKeyTrackerTest, CapsLockHeld) {
  // The key is held: the lock state (on or off) does not matter.
  Modifier(IBUS_Caps_Lock, kEvCapsLock, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_LOCK_MASK), apl::kCapsLock);
  EXPECT_EQ(Press(IBUS_R, kEvR, IBUS_LOCK_MASK | IBUS_SHIFT_MASK),
            apl::kCapsLock | apl::kShift);
  Modifier(IBUS_Caps_Lock, kEvCapsLock, IBUS_LOCK_MASK | IBUS_RELEASE_MASK);
  // The lock is on, but the key is not held.
  EXPECT_EQ(Press(IBUS_R, kEvR, IBUS_LOCK_MASK), 0);

  // Pressed again, which turns the lock off.
  Modifier(IBUS_Caps_Lock, kEvCapsLock, IBUS_LOCK_MASK);
  EXPECT_EQ(Press(IBUS_r, kEvR, 0), apl::kCapsLock);
  tracker_.Clear();
  EXPECT_EQ(Press(IBUS_r, kEvR, 0), 0);

  // The key is tracked by position: remapped to Ctrl, it is not Left Ctrl.
  Modifier(IBUS_Control_L, kEvCapsLock, 0);
  EXPECT_EQ(Press(IBUS_r, kEvR, IBUS_CONTROL_MASK),
            apl::kCapsLock | apl::kCtrl);
}

TEST_F(AplKeyTrackerTest, LeftAltAndCapsLockWithTheCore) {
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_left_alt = true;
  settings.shift_caps_lock = true;
  apl::Core core(settings);
  apl::KeyInput input;

  Modifier(IBUS_Alt_L, kEvLeftAlt, 0);
  ASSERT_TRUE(tracker_.Translate(IBUS_r, kEvR, IBUS_MOD1_MASK, &input));
  EXPECT_EQ(core.HandleKey(input), apl::Action::Commit("⍴"));
  Modifier(IBUS_Alt_L, kEvLeftAlt, IBUS_MOD1_MASK | IBUS_RELEASE_MASK);

  Modifier(IBUS_Caps_Lock, kEvCapsLock, 0);
  ASSERT_TRUE(tracker_.Translate(IBUS_R, kEvR, IBUS_LOCK_MASK, &input));
  EXPECT_EQ(core.HandleKey(input), apl::Action::Commit("⍴"));
  // With the key remapped to Ctrl, the chord is a shortcut.
  ASSERT_TRUE(tracker_.Translate(IBUS_r, kEvR, IBUS_CONTROL_MASK, &input));
  EXPECT_EQ(core.HandleKey(input), apl::Action::PassThrough());
}

TEST_F(AplKeyTrackerTest, PhysicalKey) {
  EXPECT_EQ(Press(IBUS_Tab, kEvTab, 0), 0);
  EXPECT_EQ(last_code_, "Tab");
  // Keys without a known physical position.
  EXPECT_EQ(Press(IBUS_r, 0, 0), 0);
  EXPECT_EQ(last_code_, "");
  EXPECT_EQ(Press(IBUS_r, 0x3FF, 0), 0);
  EXPECT_EQ(last_code_, "");
  EXPECT_EQ(Press(IBUS_r, 0x10000, 0), 0);
  EXPECT_EQ(last_code_, "");
}

// The tracker and the core together, as the engine uses them.
TEST_F(AplKeyTrackerTest, WithTheCore) {
  apl::Settings settings;
  settings.shift_right_alt = true;
  apl::Core core(settings);
  const auto handle = [&](uint keyval, uint keycode, uint state) {
    apl::KeyInput input;
    if (!tracker_.Translate(keyval, keycode, state, &input)) {
      return std::string("(none)");
    }
    const apl::Action action = core.HandleKey(input);
    return action.kind == apl::Action::Kind::kCommit ? action.text
                                                     : std::string("(pass)");
  };

  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt, 0);
  EXPECT_EQ(handle(kKeysymSmallElementOf, kEvE, IBUS_MOD5_MASK), "∊");
  EXPECT_EQ(handle(IBUS_E, kEvE, IBUS_MOD5_MASK | IBUS_SHIFT_MASK), "⍷");
  EXPECT_EQ(handle(IBUS_Tab, kEvTab, IBUS_MOD5_MASK), "(pass)");
  EXPECT_EQ(handle(IBUS_r, kEvR, IBUS_MOD5_MASK | IBUS_CONTROL_MASK),
            "(pass)");
  Modifier(IBUS_ISO_Level3_Shift, kEvRightAlt,
           IBUS_MOD5_MASK | IBUS_RELEASE_MASK);
  // Stale Mod5 without Right Alt.
  EXPECT_EQ(handle(IBUS_a, 30, IBUS_MOD5_MASK), "(pass)");

  Modifier(IBUS_Control_R, kEvRightCtrl, 0);
  EXPECT_EQ(handle(IBUS_r, kEvR, IBUS_CONTROL_MASK), "⍴");
  Modifier(IBUS_Control_R, kEvRightCtrl,
           IBUS_CONTROL_MASK | IBUS_RELEASE_MASK);
  Modifier(IBUS_Control_L, kEvLeftCtrl, 0);
  EXPECT_EQ(handle(IBUS_c, 46, IBUS_CONTROL_MASK), "(pass)");
}

}  // namespace
}  // namespace ibus
}  // namespace mozc
