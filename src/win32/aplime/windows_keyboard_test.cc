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


#include "win32/aplime/windows_keyboard.h"

#include <objbase.h>

#include <algorithm>
#include <string>

#include "testing/gunit.h"
#include "win32/aplime/layout_check.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

bool HasCharacter(const LayoutTraits& traits, uint16_t scan_code,
                  bool with_shift, const std::string& text) {
  return std::any_of(traits.altgr_characters.begin(),
                     traits.altgr_characters.end(),
                     [&](const AltGrCharacter& c) {
                       return c.scan_code == scan_code &&
                              c.with_shift == with_shift && c.text == text;
                     });
}

TEST(WindowsKeyboardTest, ImeProfileString) {
  EXPECT_EQ(ImeProfileString(0x0809),
            L"0809:{DBD48670-8B9A-42BF-9726-CB6C1433F8B7}"
            L"{BC87A71D-1DD9-4F7B-BC72-1741B7E9041B}");
}

TEST(WindowsKeyboardTest, UnitedKingdom) {
  const LayoutTraits traits = ReadLayoutDll(L"kbduk.dll");
  ASSERT_TRUE(traits.known);
  EXPECT_TRUE(traits.has_altgr);
  EXPECT_FALSE(traits.right_ctrl_taken);
  EXPECT_TRUE(HasCharacter(traits, 0x05, false, "€"));  // AltGr+4
  EXPECT_TRUE(HasCharacter(traits, 0x12, false, "é"));  // AltGr+E
  EXPECT_TRUE(HasCharacter(traits, 0x12, true, "É"));   // Shift+AltGr+E
}

TEST(WindowsKeyboardTest, UnitedStates) {
  const LayoutTraits traits = ReadLayoutDll(L"kbdus.dll");
  ASSERT_TRUE(traits.known);
  EXPECT_FALSE(traits.has_altgr);
  EXPECT_FALSE(traits.right_ctrl_taken);
  EXPECT_TRUE(traits.altgr_characters.empty());
}

TEST(WindowsKeyboardTest, German) {
  const LayoutTraits traits = ReadLayoutDll(L"kbdgr.dll");
  ASSERT_TRUE(traits.known);
  EXPECT_TRUE(traits.has_altgr);
  EXPECT_TRUE(HasCharacter(traits, 0x10, false, "@"));  // AltGr+Q
  EXPECT_TRUE(HasCharacter(traits, 0x08, false, "{"));  // AltGr+7
}

TEST(WindowsKeyboardTest, CanadianMultilingualTakesRightCtrl) {
  const LayoutTraits traits = ReadLayoutDll(L"kbdcan.dll");
  ASSERT_TRUE(traits.known);
  EXPECT_TRUE(traits.right_ctrl_taken);
  EXPECT_TRUE(traits.has_altgr);
}

TEST(WindowsKeyboardTest, OnlySystemLayoutDlls) {
  EXPECT_FALSE(ReadLayoutDll(L"").known);
  EXPECT_FALSE(ReadLayoutDll(L"C:\\Windows\\System32\\kbdus.dll").known);
  EXPECT_FALSE(ReadLayoutDll(L"no_such_layout.dll").known);
}

TEST(WindowsKeyboardTest, ReadLayoutByIdentifier) {
  WindowsKeyboard keyboard;
  const LayoutTraits traits = keyboard.ReadLayout(0x00000809);
  ASSERT_TRUE(traits.known);
  EXPECT_EQ(traits.name, "United Kingdom");
  EXPECT_FALSE(keyboard.ReadLayout(0x0000F00D).known);
}

TEST(WindowsKeyboardTest, ReadSetupDoesNotFail) {
  // The person's setup varies; this only checks that reading it works.
  ASSERT_TRUE(SUCCEEDED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
  WindowsKeyboard keyboard;
  const KeyboardSetup setup = keyboard.ReadSetup();
  for (const LanguageEntry& language : setup.languages) {
    EXPECT_FALSE(language.tag.empty());
    EXPECT_NE(language.langid, 0);
  }
  ::CoUninitialize();
}

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc
