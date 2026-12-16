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

#include "apl/core.h"
#include "testing/gunit.h"

namespace mozc {
namespace mac {
namespace {

// kVK_* codes from <HIToolbox/Events.h>.
constexpr uint16_t kVkA = 0x00;
constexpr uint16_t kVkE = 0x0E;
constexpr uint16_t kVkR = 0x0F;
constexpr uint16_t kVk2 = 0x13;
constexpr uint16_t kVkCommand = 0x37;
constexpr uint16_t kVkOption = 0x3A;
constexpr uint16_t kVkControl = 0x3B;
constexpr uint16_t kVkRightCommand = 0x36;
constexpr uint16_t kVkRightOption = 0x3D;
constexpr uint16_t kVkRightControl = 0x3E;
constexpr uint16_t kVkUnknown = 0x7F;  // No W3C code.

// NX_NONCOALSESCEDMASK: set in most real events, and meaningless here.
constexpr uint32_t kNonCoalesced = 0x100;

constexpr uint32_t kRightControl = kMacFlagControl | kMacFlagRightControl;
constexpr uint32_t kLeftControl = kMacFlagControl | kMacFlagLeftControl;
constexpr uint32_t kRightOption = kMacFlagOption | kMacFlagRightOption;
constexpr uint32_t kLeftOption = kMacFlagOption | kMacFlagLeftOption;
constexpr uint32_t kRightCommand = kMacFlagCommand | kMacFlagRightCommand;
constexpr uint32_t kLeftCommand = kMacFlagCommand | kMacFlagLeftCommand;
constexpr uint32_t kLeftShift = kMacFlagShift | kMacFlagLeftShift;

TEST(AplKeyTranslatorTest, PlainKeys) {
  AplKeyTranslator translator;
  apl::KeyInput input = translator.OnKeyDown(kVkR, kNonCoalesced, "r");
  EXPECT_EQ(input.code, "KeyR");
  EXPECT_EQ(input.modifiers, 0);
  EXPECT_EQ(input.text, "r");

  input = translator.OnKeyDown(kVk2, kLeftShift | kNonCoalesced, "\"");
  EXPECT_EQ(input.code, "Digit2");
  EXPECT_EQ(input.modifiers, apl::kShift);

  // Caps Lock is not a modifier for the core.
  input = translator.OnKeyDown(kVkA, kMacFlagCapsLock, "A");
  EXPECT_EQ(input.modifiers, 0);
}

TEST(AplKeyTranslatorTest, UnknownKeyHasNoCode) {
  AplKeyTranslator translator;
  EXPECT_EQ(translator.OnKeyDown(kVkUnknown, kRightControl, "").code, "");
}

TEST(AplKeyTranslatorTest, SidesFromTheEvent) {
  AplKeyTranslator translator;
  EXPECT_EQ(translator.OnKeyDown(kVkR, kRightControl, "").modifiers,
            apl::kRightCtrl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kLeftControl, "").modifiers,
            apl::kLeftCtrl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kRightOption, "").modifiers,
            apl::kRightAlt);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kLeftOption, "").modifiers,
            apl::kLeftAlt);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kRightCommand, "").modifiers,
            apl::kRightMeta);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kLeftCommand, "").modifiers,
            apl::kLeftMeta);
  EXPECT_EQ(
      translator.OnKeyDown(kVkE, kRightControl | kLeftShift, "").modifiers,
      apl::kRightCtrl | apl::kShift);
  // Both Control keys.
  EXPECT_EQ(
      translator.OnKeyDown(kVkR, kRightControl | kMacFlagLeftControl, "")
          .modifiers,
      apl::kLeftCtrl | apl::kRightCtrl);
  // Control with Option.
  EXPECT_EQ(translator.OnKeyDown(kVkR, kRightControl | kLeftOption, "")
                .modifiers,
            apl::kRightCtrl | apl::kLeftAlt);
}

TEST(AplKeyTranslatorTest, SideBitsOfAModifierNotHeldAreIgnored) {
  AplKeyTranslator translator;
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagRightControl, "").modifiers,
            0);
}

TEST(AplKeyTranslatorTest, UnknownSide) {
  AplKeyTranslator translator;
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagControl, "").modifiers,
            apl::kCtrl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagOption, "").modifiers,
            apl::kAlt);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagCommand, "").modifiers,
            apl::kMeta);
}

TEST(AplKeyTranslatorTest, SideFromFlagsChangedWithoutDeviceBits) {
  AplKeyTranslator translator;
  // Right Control down, with flags-changed and key-down events that do not
  // say which side.
  translator.OnFlagsChanged(kVkRightControl, kMacFlagControl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagControl, "").modifiers,
            apl::kRightCtrl);
  // Left Control down too, then Right Control up.
  translator.OnFlagsChanged(kVkControl, kMacFlagControl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagControl, "").modifiers,
            apl::kLeftCtrl | apl::kRightCtrl);
  translator.OnFlagsChanged(kVkRightControl, kMacFlagControl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagControl, "").modifiers,
            apl::kLeftCtrl);
  // Left Control up: Control is no longer held.
  translator.OnFlagsChanged(kVkControl, 0);
  EXPECT_EQ(translator.OnKeyDown(kVkR, 0, "").modifiers, 0);
  // The tracked side is gone too.
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagControl, "").modifiers,
            apl::kCtrl);
}

TEST(AplKeyTranslatorTest, SideFromFlagsChangedWithDeviceBits) {
  AplKeyTranslator translator;
  translator.OnFlagsChanged(kVkRightOption, kRightOption);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagOption, "").modifiers,
            apl::kRightAlt);
  translator.OnFlagsChanged(kVkRightCommand, kRightOption | kRightCommand);
  EXPECT_EQ(translator
                .OnKeyDown(kVkR, kMacFlagOption | kMacFlagCommand, "")
                .modifiers,
            apl::kRightAlt | apl::kRightMeta);
  translator.OnFlagsChanged(kVkRightOption, kRightCommand);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagCommand, "").modifiers,
            apl::kRightMeta);
  translator.OnFlagsChanged(kVkCommand, kLeftCommand | kMacFlagRightCommand);
  translator.OnFlagsChanged(kVkRightCommand, kLeftCommand);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagCommand, "").modifiers,
            apl::kLeftMeta);
  translator.OnFlagsChanged(kVkOption, kLeftOption | kLeftCommand);
  EXPECT_EQ(translator
                .OnKeyDown(kVkR, kMacFlagOption | kMacFlagCommand, "")
                .modifiers,
            apl::kLeftAlt | apl::kLeftMeta);
}

TEST(AplKeyTranslatorTest, TheEventWinsOverTheTrackedSide) {
  AplKeyTranslator translator;
  translator.OnFlagsChanged(kVkControl, kMacFlagControl);
  EXPECT_EQ(translator.OnKeyDown(kVkR, kRightControl, "").modifiers,
            apl::kRightCtrl);
}

TEST(AplKeyTranslatorTest, ClearForgetsTheSides) {
  AplKeyTranslator translator;
  translator.OnFlagsChanged(kVkRightControl, kMacFlagControl);
  translator.Clear();
  EXPECT_EQ(translator.OnKeyDown(kVkR, kMacFlagControl, "").modifiers,
            apl::kCtrl);
}

}  // namespace
}  // namespace mac
}  // namespace mozc
