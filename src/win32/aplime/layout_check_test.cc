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


#include "win32/aplime/layout_check.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "absl/strings/str_format.h"
#include "apl/settings.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Not;

using Kind = Finding::Kind;

constexpr uint32_t kUk = 0x00000809;
constexpr uint32_t kIrish = 0x00001809;
constexpr uint32_t kUs = 0x00000409;
constexpr uint32_t kGerman = 0x00000407;
constexpr uint32_t kCanadianFrench = 0x00001009;
constexpr uint32_t kCanadianMultilingual = 0x00011009;

constexpr uint16_t kScanDigit4 = 0x05;
constexpr uint16_t kScanDigit7 = 0x08;
constexpr uint16_t kScanKeyQ = 0x10;
constexpr uint16_t kScanKeyE = 0x12;
constexpr uint16_t kScanKeyX = 0x2D;

LayoutTraits Traits(const char* name) {
  LayoutTraits traits;
  traits.known = true;
  traits.name = name;
  return traits;
}

class FakeKeyboardSystem : public KeyboardSystem {
 public:
  FakeKeyboardSystem() {
    layouts_[kUk] = Traits("United Kingdom");
    layouts_[kUk].has_altgr = true;
    layouts_[kUk].altgr_characters = {{kScanDigit4, false, "€"},
                                      {kScanKeyE, false, "é"},
                                      {kScanKeyE, true, "É"}};
    layouts_[kIrish] = Traits("Irish");
    layouts_[kIrish].has_altgr = true;
    layouts_[kUs] = Traits("US");
    layouts_[kGerman] = Traits("German");
    layouts_[kGerman].has_altgr = true;
    // AltGr+Q is @ and AltGr+7 is { on the German layout. The APL layout
    // has no Shift glyph on X; a Shift+AltGr character there is not taken.
    layouts_[kGerman].altgr_characters = {{kScanKeyQ, false, "@"},
                                          {kScanDigit7, false, "{"},
                                          {kScanKeyX, true, "»"}};
    layouts_[kCanadianFrench] = Traits("Canadian French");
    layouts_[kCanadianFrench].has_altgr = true;
    layouts_[kCanadianMultilingual] =
        Traits("Canadian Multilingual Standard");
    layouts_[kCanadianMultilingual].has_altgr = true;
    layouts_[kCanadianMultilingual].right_ctrl_taken = true;
    setup_.registered = {0x0809, 0x0409, 0x1009, 0x0C0C, 0x0407};
  }

  KeyboardSetup ReadSetup() override { return setup_; }
  LayoutTraits ReadLayout(uint32_t klid) override {
    ++reads_[klid];
    auto it = layouts_.find(klid);
    return it == layouts_.end() ? LayoutTraits() : it->second;
  }
  bool RemoveImeFromKeyboardList(uint16_t langid) override {
    calls_.push_back(absl::StrFormat("remove %04X", langid));
    for (LanguageEntry& language : setup_.languages) {
      if (language.langid == langid) language.ime_listed = false;
    }
    setup_.switched_off.push_back(langid);
    return !fail_;
  }
  bool SwitchImeOn(uint16_t langid) override {
    calls_.push_back(absl::StrFormat("on %04X", langid));
    std::erase(setup_.switched_off, langid);
    return !fail_;
  }

  void AddLanguage(const char* tag, uint16_t langid,
                   std::vector<uint32_t> keyboards, bool ime_listed = false) {
    setup_.languages.push_back(
        {.tag = tag, .langid = langid, .keyboards = std::move(keyboards),
         .ime_listed = ime_listed});
  }

  KeyboardSetup setup_;
  std::map<uint32_t, LayoutTraits> layouts_;
  std::map<uint32_t, int> reads_;
  std::vector<std::string> calls_;
  bool fail_ = false;
};

std::vector<Kind> Kinds(const std::vector<Finding>& findings) {
  std::vector<Kind> kinds;
  for (const Finding& finding : findings) kinds.push_back(finding.kind);
  return kinds;
}

TEST(LayoutCheckTest, FollowedKeyboardIsTheLowestLayoutId) {
  LanguageEntry language;
  EXPECT_EQ(FollowedKeyboard(language), 0);
  language.keyboards = {kCanadianMultilingual, kUs};
  EXPECT_EQ(FollowedKeyboard(language), kUs);
  language.keyboards = {kCanadianMultilingual, kCanadianFrench};
  EXPECT_EQ(FollowedKeyboard(language), kCanadianFrench);
}

// "UK keyboard, one language. The installer registers the IME."
TEST(LayoutCheckTest, UkKeyboardRegisteredOnly) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk});
  EXPECT_THAT(CheckKeyboard(system, apl::Settings()), IsEmpty());

  std::vector<std::string> log;
  EXPECT_TRUE(RepairKeyboard(system, &log));
  EXPECT_THAT(system.calls_, IsEmpty());
  EXPECT_THAT(log, IsEmpty());
}

// "The same person adds an Irish keyboard in Settings. The IME is back on
// US. Removing the Irish keyboard does not fix it. The repair does."
TEST(LayoutCheckTest, ImeInKeyboardListIsRepaired) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk}, /*ime_listed=*/true);
  std::vector<Finding> findings = CheckKeyboard(system, apl::Settings());
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kImeInKeyboardList));
  EXPECT_TRUE(findings[0].repairable());
  EXPECT_EQ(findings[0].language, "en-GB");
  EXPECT_THAT(findings[0].message, HasSubstr("has put it on the US layout"));
  EXPECT_THAT(findings[0].message, HasSubstr("instead of United Kingdom"));
  EXPECT_TRUE(AnyRepairable(findings));

  std::vector<std::string> log;
  EXPECT_TRUE(RepairKeyboard(system, &log));
  EXPECT_THAT(system.calls_, ElementsAre("remove 0809", "on 0809"));
  EXPECT_EQ(log.size(), 2);
  EXPECT_THAT(CheckKeyboard(system, apl::Settings()), IsEmpty());
}

TEST(LayoutCheckTest, ImeInKeyboardListWithALayoutBeforeUs) {
  // German (0407) sorts before US, so the placeholder may not win.
  FakeKeyboardSystem system;
  system.AddLanguage("de-DE", 0x0407, {kGerman}, /*ime_listed=*/true);
  const std::vector<Finding> findings = CheckKeyboard(system, apl::Settings());
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kImeInKeyboardList));
  EXPECT_THAT(findings[0].message, HasSubstr("may put it on the US layout"));
}

TEST(LayoutCheckTest, TwoKeyboardsAndImeInListTogether) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk, kIrish}, /*ime_listed=*/true);
  const std::vector<Finding> findings = CheckKeyboard(system, apl::Settings());
  EXPECT_THAT(Kinds(findings),
              ElementsAre(Kind::kImeInKeyboardList, Kind::kTwoKeyboards));
}

// "An administrator runs Set-WinUserLanguageList without the IME in the
// list. The IME is switched off for that user."
TEST(LayoutCheckTest, SwitchedOffIsRepaired) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk});
  system.setup_.switched_off = {0x0809};
  const std::vector<Finding> findings = CheckKeyboard(system, apl::Settings());
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kImeSwitchedOff));
  EXPECT_TRUE(findings[0].repairable());

  EXPECT_TRUE(RepairKeyboard(system, nullptr));
  EXPECT_THAT(system.calls_, ElementsAre("on 0809"));
  EXPECT_THAT(CheckKeyboard(system, apl::Settings()), IsEmpty());
}

TEST(LayoutCheckTest, RepairReportsFailure) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk}, /*ime_listed=*/true);
  system.fail_ = true;
  std::vector<std::string> log;
  EXPECT_FALSE(RepairKeyboard(system, &log));
  ASSERT_EQ(log.size(), 2);
  EXPECT_THAT(log[0], HasSubstr("failed"));
}

// "Two layouts, each under its own language. ... This is the supported
// arrangement for APL on two layouts." (Here with US under both.)
TEST(LayoutCheckTest, TwoLayoutsEachUnderItsOwnLanguage) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-CA", 0x1009, {kUs});
  system.AddLanguage("en-US", 0x0409, {kUs});
  apl::Settings settings;
  EXPECT_THAT(CheckKeyboard(system, settings), IsEmpty());
}

// "Two layouts under one language. French (Canada) holds both Canadian
// Multilingual and the US keyboard. The IME follows only the one with the
// lower layout code, here US."
TEST(LayoutCheckTest, TwoLayoutsUnderOneLanguage) {
  FakeKeyboardSystem system;
  system.AddLanguage("fr-CA", 0x0C0C, {kCanadianMultilingual, kUs});
  system.setup_.languages[0].display_name = "French (Canada)";
  apl::Settings settings;
  const std::vector<Finding> findings = CheckKeyboard(system, settings);
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kTwoKeyboards));
  EXPECT_THAT(findings[0].message,
              HasSubstr("French (Canada) (fr-CA) has 2 keyboards "
                        "(Canadian Multilingual Standard, US)"));
  EXPECT_THAT(findings[0].message, HasSubstr("plain characters with US,"));
  EXPECT_FALSE(findings[0].repairable());
}

// "IME registered for one language only. ... it never appears under English
// (United States)."
TEST(LayoutCheckTest, NoImeForLanguage) {
  FakeKeyboardSystem system;
  system.setup_.registered = {0x0C0C};
  system.AddLanguage("en-US", 0x0409, {kUs});
  system.AddLanguage("fr-CA", 0x0C0C, {kCanadianFrench});
  const std::vector<Finding> findings = CheckKeyboard(system, apl::Settings());
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kNoImeForLanguage));
  EXPECT_EQ(findings[0].language, "en-US");
  EXPECT_FALSE(AnyRepairable(findings));
}

TEST(LayoutCheckTest, CanadianMultilingualTakesRightCtrl) {
  FakeKeyboardSystem system;
  system.AddLanguage("fr-CA", 0x0C0C, {kCanadianMultilingual});
  const std::vector<Finding> findings = CheckKeyboard(system, apl::Settings());
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kShiftKeyUsedByLayout));
  EXPECT_THAT(findings[0].message,
              HasSubstr("uses Right Ctrl for its own characters"));
  // Its Right Alt is AltGr too, so only Left Ctrl or the Windows key is
  // left (until the prefix key types).
  EXPECT_THAT(findings[0].message, HasSubstr("Left Ctrl or the Windows key"));
}

TEST(LayoutCheckTest, RightAltOnGermanTakesItsAltGrCharacters) {
  FakeKeyboardSystem system;
  system.AddLanguage("de-DE", 0x0407, {kGerman});
  apl::Settings settings;
  settings.shift_right_ctrl = false;
  settings.shift_right_alt = true;
  const std::vector<Finding> findings = CheckKeyboard(system, settings);
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kShiftKeyUsedByLayout));
  EXPECT_THAT(findings[0].message, HasSubstr("types @ {."));
  EXPECT_THAT(findings[0].message, HasSubstr("choose it instead"));
}

TEST(LayoutCheckTest, RightAltOnUkTakesEuroAndAccents) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk});
  apl::Settings settings;
  settings.shift_right_alt = true;  // Right Ctrl stays on too.
  const std::vector<Finding> findings = CheckKeyboard(system, settings);
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kShiftKeyUsedByLayout));
  // E has an APL glyph at both levels, so é and É are both taken.
  EXPECT_THAT(findings[0].message, HasSubstr("types € é É."));
  // Right Ctrl is already chosen: no suggestion.
  EXPECT_THAT(findings[0].message, Not(HasSubstr("choose it")));
}

TEST(LayoutCheckTest, RightAltOnUsIsFree) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-US", 0x0409, {kUs});
  apl::Settings settings;
  settings.shift_right_alt = true;
  EXPECT_THAT(CheckKeyboard(system, settings), IsEmpty());
}

TEST(LayoutCheckTest, NoShiftKeyCheckWhenAplInputIsOff) {
  FakeKeyboardSystem system;
  system.AddLanguage("fr-CA", 0x0C0C, {kCanadianMultilingual});
  apl::Settings settings;
  settings.layout = "";
  EXPECT_THAT(CheckKeyboard(system, settings), IsEmpty());
}

TEST(LayoutCheckTest, UnreadableLayoutIsNotReported) {
  FakeKeyboardSystem system;
  system.AddLanguage("xx-XX", 0x0809, {0x0000F00D});
  apl::Settings settings;
  settings.shift_right_alt = true;
  EXPECT_THAT(CheckKeyboard(system, settings), IsEmpty());
}

TEST(LayoutCheckTest, WindowsKey) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk});
  apl::Settings settings;
  settings.shift_meta = true;
  const std::vector<Finding> findings = CheckKeyboard(system, settings);
  ASSERT_THAT(Kinds(findings), ElementsAre(Kind::kWindowsKeyTaken));
  EXPECT_TRUE(findings[0].language.empty());
}

TEST(LayoutCheckTest, EachLayoutIsReadOnce) {
  FakeKeyboardSystem system;
  system.AddLanguage("en-GB", 0x0809, {kUk, kUs});
  system.AddLanguage("en-US", 0x0409, {kUs});
  apl::Settings settings;
  settings.shift_right_alt = true;
  CheckKeyboard(system, settings);
  EXPECT_EQ(system.reads_[kUs], 1);
  EXPECT_EQ(system.reads_[kUk], 1);
}

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc
