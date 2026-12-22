// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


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
            L"0809:{B8181C8C-894C-41D7-9280-B251C161940E}"
            L"{C5331520-2F3E-4C31-8801-D8B8D8BCEA8C}");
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
