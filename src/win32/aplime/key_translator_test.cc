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


#include "win32/aplime/key_translator.h"

#include <cstdint>
#include <string>

#include "apl/core.h"
#include "apl/settings.h"
#include "testing/gunit.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

constexpr uint32_t kVkE = 'E';
constexpr uint32_t kVkR = 'R';
constexpr uint32_t kVkLeftControl = 0xA2;
constexpr uint32_t kVkRightMenu = 0xA5;
constexpr uint32_t kVkPacket = 0xE7;
constexpr uint16_t kScanE = 0x12;
constexpr uint16_t kScanR = 0x13;

// The core's answer for a press of R or E.
std::string Type(uint32_t vk, uint16_t scan, const ModifierKeys& keys,
                 bool altgr_layout, const apl::Settings& settings) {
  apl::KeyInput input;
  if (!TranslateKey(vk, scan, keys, altgr_layout, &input)) {
    return "(not a key)";
  }
  apl::Core core(settings);
  const apl::Action action = core.HandleKey(input);
  return action.kind == apl::Action::Kind::kCommit ? action.text : "(pass)";
}

TEST(KeyTranslatorTest, ScanCodeFromLParam) {
  // R: repeat count 1, scan code 0x13.
  EXPECT_EQ(ScanCodeFromLParam(0x00130001), 0x0013);
  // Right Ctrl: scan code 0x1D with the extended-key flag.
  EXPECT_EQ(ScanCodeFromLParam(0x011D0001), 0xE01D);
  // The previous-state and transition bits do not matter.
  EXPECT_EQ(ScanCodeFromLParam(0xC0130001), 0x0013);
}

TEST(KeyTranslatorTest, CodeAndSides) {
  apl::KeyInput input;
  ModifierKeys keys;
  keys.right_ctrl = true;
  keys.left_shift = true;
  keys.right_win = true;
  ASSERT_TRUE(TranslateKey(kVkR, kScanR, keys, false, &input));
  EXPECT_EQ(input.code, "KeyR");
  EXPECT_EQ(input.modifiers, apl::kRightCtrl | apl::kShift | apl::kRightMeta);
  EXPECT_TRUE(input.text.empty());

  keys = ModifierKeys();
  keys.left_alt = true;
  keys.left_win = true;
  ASSERT_TRUE(TranslateKey(kVkR, kScanR, keys, false, &input));
  EXPECT_EQ(input.modifiers, apl::kLeftAlt | apl::kLeftMeta);
}

TEST(KeyTranslatorTest, ModifierKeysThemselvesAreNotKeys) {
  apl::KeyInput input;
  ModifierKeys keys;
  for (uint32_t vk : {0x10u, 0x11u, 0x12u, 0x14u, 0x5Bu, 0x5Cu, 0xA0u, 0xA1u,
                      0xA2u, 0xA3u, 0xA4u, 0xA5u, 0xE5u, kVkPacket}) {
    EXPECT_FALSE(TranslateKey(vk, 0x1D, keys, true, &input)) << vk;
  }
}

TEST(KeyTranslatorTest, UnknownScanCodeGivesEmptyCode) {
  apl::KeyInput input;
  ASSERT_TRUE(TranslateKey(kVkR, 0, ModifierKeys(), false, &input));
  EXPECT_TRUE(input.code.empty());
}

TEST(KeyTranslatorTest, RightCtrlChordsWithDefaultSettings) {
  const apl::Settings settings;  // en-GB, Right Ctrl.
  ModifierKeys keys;
  keys.right_ctrl = true;
  EXPECT_EQ(Type(kVkR, kScanR, keys, true, settings), "⍴");
  keys.right_shift = true;
  EXPECT_EQ(Type(kVkE, kScanE, keys, true, settings), "⍷");
  // Left Ctrl is a shortcut (Ctrl+R) and is left alone.
  keys = ModifierKeys();
  keys.left_ctrl = true;
  EXPECT_EQ(Type(kVkR, kScanR, keys, true, settings), "(pass)");
  // Plain typing is left alone.
  EXPECT_EQ(Type(kVkR, kScanR, ModifierKeys(), true, settings), "(pass)");
}

TEST(KeyTranslatorTest, AltGrDropsTheFakeLeftCtrl) {
  apl::Settings settings;
  settings.shift_right_alt = true;
  // AltGr on a layout that has it: Windows reports Left Ctrl as well.
  ModifierKeys altgr;
  altgr.left_ctrl = true;
  altgr.right_alt = true;
  EXPECT_EQ(Type(kVkR, kScanR, altgr, /*altgr_layout=*/true, settings), "⍴");
  // The same keys on a layout without AltGr are Ctrl+Alt, a shortcut.
  EXPECT_EQ(Type(kVkR, kScanR, altgr, /*altgr_layout=*/false, settings),
            "(pass)");
  // Right Alt alone on a layout without AltGr.
  ModifierKeys right_alt;
  right_alt.right_alt = true;
  EXPECT_EQ(Type(kVkR, kScanR, right_alt, false, settings), "⍴");
  // Left Alt is a shortcut on any layout.
  ModifierKeys left_alt;
  left_alt.left_alt = true;
  EXPECT_EQ(Type(kVkR, kScanR, left_alt, true, settings), "(pass)");
}

TEST(KeyTranslatorTest, AltGrIsNotLeftCtrl) {
  // With Left Ctrl as the APL shift key, AltGr must not count as Left Ctrl.
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_left_ctrl = true;
  ModifierKeys altgr;
  altgr.left_ctrl = true;
  altgr.right_alt = true;
  EXPECT_EQ(Type(kVkR, kScanR, altgr, true, settings), "(pass)");
  ModifierKeys left_ctrl;
  left_ctrl.left_ctrl = true;
  EXPECT_EQ(Type(kVkR, kScanR, left_ctrl, true, settings), "⍴");
}

TEST(KeyTranslatorTest, AltGrWithRightAltOffKeepsTheLayoutsCharacter) {
  // Right Alt is not an APL shift key (the default): AltGr+key goes to the
  // application, which types the layout's own AltGr character.
  const apl::Settings settings;
  ModifierKeys altgr;
  altgr.left_ctrl = true;
  altgr.right_alt = true;
  EXPECT_EQ(Type(kVkR, kScanR, altgr, true, settings), "(pass)");
}

TEST(KeyTranslatorTest, WindowsKey) {
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_meta = true;
  ModifierKeys keys;
  keys.left_win = true;
  EXPECT_EQ(Type(kVkR, kScanR, keys, true, settings), "⍴");
  keys.left_win = false;
  keys.right_win = true;
  EXPECT_EQ(Type(kVkR, kScanR, keys, true, settings), "⍴");
}

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc
