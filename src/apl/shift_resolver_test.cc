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

#include "apl/shift_resolver.h"

#include <optional>

#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "apl/layout.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace apl {
namespace {

using ::mozc::commands::KeyEvent;
using AplConfig = ::mozc::config::Config::AplConfig;
using ::testing::Eq;
using ::testing::Optional;

KeyEvent MakeKey(absl::string_view physical_key,
                 absl::Span<const KeyEvent::ModifierKey> modifiers) {
  KeyEvent key;
  key.set_key_code('r');
  if (!physical_key.empty()) {
    key.set_physical_key(physical_key);
  }
  for (const KeyEvent::ModifierKey modifier : modifiers) {
    key.add_modifier_keys(modifier);
  }
  return key;
}

// What the Windows frontend sends for each chord on a UK keyboard.
constexpr KeyEvent::ModifierKey kAltGr[] = {
    KeyEvent::CTRL, KeyEvent::ALT, KeyEvent::LEFT_CTRL, KeyEvent::RIGHT_ALT};
constexpr KeyEvent::ModifierKey kAltGrShift[] = {
    KeyEvent::SHIFT, KeyEvent::CTRL, KeyEvent::ALT, KeyEvent::LEFT_CTRL,
    KeyEvent::RIGHT_ALT};
constexpr KeyEvent::ModifierKey kCtrlLeftAlt[] = {
    KeyEvent::CTRL, KeyEvent::ALT, KeyEvent::LEFT_CTRL, KeyEvent::LEFT_ALT};
constexpr KeyEvent::ModifierKey kLeftCtrl[] = {
    KeyEvent::CTRL, KeyEvent::LEFT_CTRL};
constexpr KeyEvent::ModifierKey kLeftCtrlShift[] = {
    KeyEvent::SHIFT, KeyEvent::CTRL, KeyEvent::LEFT_CTRL};
constexpr KeyEvent::ModifierKey kRightCtrl[] = {
    KeyEvent::CTRL, KeyEvent::RIGHT_CTRL};
constexpr KeyEvent::ModifierKey kLeftAlt[] = {
    KeyEvent::ALT, KeyEvent::LEFT_ALT};

AplConfig MakeConfig(bool altgr, bool left_ctrl, bool right_ctrl) {
  AplConfig config;
  config.set_shift_altgr(altgr);
  config.set_shift_left_ctrl(left_ctrl);
  config.set_shift_right_ctrl(right_ctrl);
  return config;
}

class ShiftResolverTest : public ::testing::Test {
 protected:
  void SetUp() override {
    layout_ = Layout::Get("en-GB");
    ASSERT_NE(layout_, nullptr);
  }

  std::optional<absl::string_view> Resolve(const KeyEvent& key,
                                           const AplConfig& config) const {
    return ResolveShiftedGlyph(key, config, *layout_);
  }

  const Layout* layout_ = nullptr;
};

TEST_F(ShiftResolverTest, DefaultConfigIsAltGrAndRightCtrl) {
  const AplConfig config;
  EXPECT_TRUE(config.shift_altgr());
  EXPECT_FALSE(config.shift_left_ctrl());
  EXPECT_TRUE(config.shift_right_ctrl());

  EXPECT_THAT(Resolve(MakeKey("KeyR", kAltGr), config), Optional(Eq("⍴")));
  EXPECT_THAT(Resolve(MakeKey("KeyE", kAltGrShift), config),
              Optional(Eq("⍷")));
  EXPECT_THAT(Resolve(MakeKey("Digit4", kAltGr), config), Optional(Eq("≤")));
  EXPECT_THAT(Resolve(MakeKey("Digit4", kAltGrShift), config),
              Optional(Eq("⍋")));
  EXPECT_THAT(Resolve(MakeKey("Backquote", kAltGr), config),
              Optional(Eq("⋄")));
  EXPECT_THAT(Resolve(MakeKey("KeyR", kRightCtrl), config), Optional(Eq("⍴")));
  EXPECT_THAT(Resolve(MakeKey("KeyC", kRightCtrl), config), Optional(Eq("∩")));
  // Left Ctrl and real Ctrl+Alt are application shortcuts.
  EXPECT_EQ(Resolve(MakeKey("KeyC", kLeftCtrl), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kCtrlLeftAlt), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kLeftAlt), config), std::nullopt);
}

TEST_F(ShiftResolverTest, PlainAndShiftedKeysGiveNothing) {
  const AplConfig config = MakeConfig(true, true, true);
  EXPECT_EQ(Resolve(MakeKey("KeyR", {}), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", {KeyEvent::SHIFT}), config),
            std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", {KeyEvent::CAPS}), config), std::nullopt);
}

TEST_F(ShiftResolverTest, GenericBitsWithoutSideNeverCount) {
  const AplConfig config = MakeConfig(true, true, true);
  EXPECT_EQ(Resolve(MakeKey("KeyR", {KeyEvent::CTRL}), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", {KeyEvent::CTRL, KeyEvent::ALT}), config),
            std::nullopt);
}

TEST_F(ShiftResolverTest, LeftCtrlOnly) {
  const AplConfig config = MakeConfig(false, true, false);
  EXPECT_THAT(Resolve(MakeKey("KeyR", kLeftCtrl), config), Optional(Eq("⍴")));
  EXPECT_THAT(Resolve(MakeKey("KeyE", kLeftCtrlShift), config),
              Optional(Eq("⍷")));
  EXPECT_EQ(Resolve(MakeKey("KeyR", kRightCtrl), config), std::nullopt);
  // AltGr includes a (fake) left Ctrl, but is not Left Ctrl.
  EXPECT_EQ(Resolve(MakeKey("KeyR", kAltGr), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kCtrlLeftAlt), config), std::nullopt);
}

TEST_F(ShiftResolverTest, RightCtrlOnly) {
  const AplConfig config = MakeConfig(false, false, true);
  EXPECT_THAT(Resolve(MakeKey("KeyR", kRightCtrl), config), Optional(Eq("⍴")));
  EXPECT_EQ(Resolve(MakeKey("KeyR", kLeftCtrl), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kAltGr), config), std::nullopt);
}

TEST_F(ShiftResolverTest, AltGrAndBothCtrls) {
  const AplConfig config = MakeConfig(true, true, true);
  EXPECT_THAT(Resolve(MakeKey("KeyR", kAltGr), config), Optional(Eq("⍴")));
  EXPECT_THAT(Resolve(MakeKey("KeyR", kLeftCtrl), config), Optional(Eq("⍴")));
  EXPECT_THAT(Resolve(MakeKey("KeyR", kRightCtrl), config), Optional(Eq("⍴")));
  EXPECT_EQ(Resolve(MakeKey("KeyR", kCtrlLeftAlt), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kLeftAlt), config), std::nullopt);
}

TEST_F(ShiftResolverTest, NothingEnabled) {
  const AplConfig config = MakeConfig(false, false, false);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kAltGr), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kLeftCtrl), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kRightCtrl), config), std::nullopt);
}

TEST_F(ShiftResolverTest, UnmappedKeyOrLevelFallsThrough) {
  const AplConfig config;
  // The UK "#~" key has no glyph, so AltGr+# keeps its normal meaning.
  EXPECT_EQ(Resolve(MakeKey("Backslash", kAltGr), config), std::nullopt);
  // KeyX has no second-level glyph.
  EXPECT_THAT(Resolve(MakeKey("KeyX", kAltGr), config), Optional(Eq("⊃")));
  EXPECT_EQ(Resolve(MakeKey("KeyX", kAltGrShift), config), std::nullopt);
  // Keys outside the layout.
  EXPECT_EQ(Resolve(MakeKey("Space", kAltGr), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("Numpad4", kAltGr), config), std::nullopt);
}

TEST_F(ShiftResolverTest, NeedsPhysicalKeyAndNoSpecialKey) {
  const AplConfig config;
  // No physical key (injected input, or a client that does not fill it).
  EXPECT_EQ(Resolve(MakeKey("", kAltGr), config), std::nullopt);

  KeyEvent key = MakeKey("KeyR", kAltGr);
  key.clear_key_code();
  key.set_special_key(KeyEvent::ENTER);
  EXPECT_EQ(Resolve(key, config), std::nullopt);
}

TEST_F(ShiftResolverTest, ReadsModifiersBitfield) {
  // KeyEventUtil::GetModifiers prefers the |modifiers| bitfield when set.
  KeyEvent key = MakeKey("KeyE", {});
  key.set_modifiers(KeyEvent::SHIFT | KeyEvent::CTRL | KeyEvent::ALT |
                    KeyEvent::LEFT_CTRL | KeyEvent::RIGHT_ALT);
  EXPECT_THAT(Resolve(key, AplConfig()), Optional(Eq("⍷")));
}

TEST_F(ShiftResolverTest, Meta) {
  constexpr KeyEvent::ModifierKey kLeftMeta[] = {KeyEvent::META,
                                                 KeyEvent::LEFT_META};
  constexpr KeyEvent::ModifierKey kRightMetaShift[] = {
      KeyEvent::SHIFT, KeyEvent::META, KeyEvent::RIGHT_META};
  constexpr KeyEvent::ModifierKey kMetaCtrl[] = {
      KeyEvent::META, KeyEvent::LEFT_META, KeyEvent::CTRL, KeyEvent::LEFT_CTRL};
  constexpr KeyEvent::ModifierKey kMetaLeftAlt[] = {
      KeyEvent::META, KeyEvent::LEFT_META, KeyEvent::ALT, KeyEvent::LEFT_ALT};

  // Off by default.
  const AplConfig defaults;
  EXPECT_FALSE(defaults.shift_meta());
  EXPECT_EQ(Resolve(MakeKey("KeyR", kLeftMeta), defaults), std::nullopt);

  AplConfig config = MakeConfig(false, false, false);
  config.set_shift_meta(true);
  // Either side, with and without Shift.
  EXPECT_THAT(Resolve(MakeKey("KeyR", kLeftMeta), config), Optional(Eq("⍴")));
  EXPECT_THAT(Resolve(MakeKey("KeyE", kRightMetaShift), config),
              Optional(Eq("⍷")));
  // Meta with Ctrl or Alt is left to the desktop or the application.
  EXPECT_EQ(Resolve(MakeKey("KeyR", kMetaCtrl), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kMetaLeftAlt), config), std::nullopt);
  // A key without a glyph falls through, e.g. Meta+Space.
  EXPECT_EQ(Resolve(MakeKey("Space", kLeftMeta), config), std::nullopt);
  // The other shift keys stay off.
  EXPECT_EQ(Resolve(MakeKey("KeyR", kAltGr), config), std::nullopt);
  EXPECT_EQ(Resolve(MakeKey("KeyR", kLeftCtrl), config), std::nullopt);
}

TEST(IsAplShiftHeldTest, MatchesResolver) {
  const AplConfig config;
  EXPECT_TRUE(IsAplShiftHeld(MakeKey("Space", kAltGr), config));
  EXPECT_FALSE(IsAplShiftHeld(MakeKey("KeyR", kLeftCtrl), config));
}

}  // namespace
}  // namespace apl
}  // namespace mozc
