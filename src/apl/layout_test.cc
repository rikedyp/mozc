// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/layout.h"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace apl {
namespace {

using Level = Layout::Level;
using ::testing::Eq;
using ::testing::HasSubstr;
using ::testing::Optional;

TEST(LayoutTest, ParsesRowsAndLevels) {
  constexpr std::string_view kTsv =
      "# comment\n"
      "\n"
      "KeyR\t⍴\n"
      "KeyE\t∊\t⍷\n"
      "KeyZ\t\t⊆\r\n"
      "KeyT\t~\t⍨\tx\ty\n";
  const std::expected<Layout, std::string> parsed = Layout::Parse(kTsv);
  ASSERT_TRUE(parsed.has_value()) << parsed.error();
  const Layout& layout = *parsed;
  EXPECT_EQ(layout.size(), 4);
  EXPECT_THAT(layout.Lookup("KeyR", Level::kApl), Optional(Eq("⍴")));
  EXPECT_EQ(layout.Lookup("KeyR", Level::kAplShift), std::nullopt);
  EXPECT_THAT(layout.Lookup("KeyE", Level::kApl), Optional(Eq("∊")));
  EXPECT_THAT(layout.Lookup("KeyE", Level::kAplShift), Optional(Eq("⍷")));
  // An empty first glyph and a CRLF line ending.
  EXPECT_EQ(layout.Lookup("KeyZ", Level::kApl), std::nullopt);
  EXPECT_THAT(layout.Lookup("KeyZ", Level::kAplShift), Optional(Eq("⊆")));
  // Extra columns are ignored.
  EXPECT_THAT(layout.Lookup("KeyT", Level::kAplShift), Optional(Eq("⍨")));
  // Keys not in the layout, and lookups are case-sensitive.
  EXPECT_EQ(layout.Lookup("KeyQ", Level::kApl), std::nullopt);
  EXPECT_EQ(layout.Lookup("keyr", Level::kApl), std::nullopt);
}

TEST(LayoutTest, EmptyInputGivesEmptyLayout) {
  const std::expected<Layout, std::string> layout = Layout::Parse("");
  ASSERT_TRUE(layout.has_value()) << layout.error();
  EXPECT_EQ(layout->size(), 0);
}

struct BadInput {
  std::string_view tsv;
  std::string_view message;
};

class LayoutParseErrorTest : public ::testing::TestWithParam<BadInput> {};

TEST_P(LayoutParseErrorTest, Rejects) {
  const std::expected<Layout, std::string> layout =
      Layout::Parse(GetParam().tsv);
  ASSERT_FALSE(layout.has_value());
  EXPECT_THAT(layout.error(), HasSubstr(GetParam().message));
}

INSTANTIATE_TEST_SUITE_P(
    BadInputs, LayoutParseErrorTest,
    ::testing::Values(
        BadInput{"KeyR\t⍴\nkeyR\t⍴\n",
                 "line 2: \"keyR\" is not a W3C key code"},
        BadInput{"Unidentified\t⍴\n", "is not a W3C key code"},
        BadInput{"KeyR ⍴\n", "is not a W3C key code"},
        BadInput{"KeyR\n", "line 1: \"KeyR\" has no glyph"},
        BadInput{"KeyR\t\t\n", "has no glyph"},
        BadInput{"KeyR\t⍴⍴\n", "is not exactly one Unicode character"},
        BadInput{"KeyR\t⍴\tab\n", "is not exactly one Unicode character"},
        BadInput{"KeyR\t\xFF\n", "is not exactly one Unicode character"},
        BadInput{"KeyR\t⍴\n#\nKeyR\t∊\n",
                 "line 3: duplicate key code \"KeyR\""}));

TEST(LayoutTest, UnknownLocale) {
  EXPECT_EQ(Layout::Get(""), nullptr);
  EXPECT_EQ(Layout::Get("en-us"), nullptr);
  EXPECT_EQ(Layout::Get("fr-FR"), nullptr);
  EXPECT_EQ(Layout::Get("en_GB"), nullptr);
}

TEST(LayoutTest, BuiltInEnGb) {
  const Layout* layout = Layout::Get("en-GB");
  ASSERT_NE(layout, nullptr);
  EXPECT_EQ(layout, Layout::Get("en-GB"));  // The same object every time.
  EXPECT_EQ(layout->size(), 47);

  EXPECT_THAT(layout->Lookup("KeyR", Level::kApl), Optional(Eq("⍴")));
  EXPECT_THAT(layout->Lookup("KeyE", Level::kAplShift), Optional(Eq("⍷")));
  EXPECT_THAT(layout->Lookup("Digit3", Level::kApl), Optional(Eq("<")));
  EXPECT_THAT(layout->Lookup("Minus", Level::kAplShift), Optional(Eq("!")));
  // UK-specific keys.
  EXPECT_THAT(layout->Lookup("Backquote", Level::kApl), Optional(Eq("⋄")));
  EXPECT_THAT(layout->Lookup("Backquote", Level::kAplShift),
              Optional(Eq("⌺")));
  EXPECT_THAT(layout->Lookup("IntlBackslash", Level::kApl),
              Optional(Eq("⊢")));
  EXPECT_THAT(layout->Lookup("IntlBackslash", Level::kAplShift),
              Optional(Eq("⊣")));
  EXPECT_THAT(layout->Lookup("Quote", Level::kApl), Optional(Eq("⍕")));
  EXPECT_THAT(layout->Lookup("Quote", Level::kAplShift), Optional(Eq("≢")));
  EXPECT_EQ(layout->Lookup("Backslash", Level::kApl), std::nullopt);
  EXPECT_EQ(layout->Lookup("Backslash", Level::kAplShift), std::nullopt);
  // A key with only the first level.
  EXPECT_THAT(layout->Lookup("KeyX", Level::kApl), Optional(Eq("⊃")));
  EXPECT_EQ(layout->Lookup("KeyX", Level::kAplShift), std::nullopt);
}

TEST(LayoutTest, BuiltInEnUs) {
  const Layout* layout = Layout::Get("en-US");
  ASSERT_NE(layout, nullptr);
  EXPECT_EQ(layout, Layout::Get("en-US"));  // The same object every time.
  EXPECT_NE(layout, Layout::Get("en-GB"));
  EXPECT_EQ(layout->size(), 47);

  // The one difference from en-GB: the tacks are on the key right of "]", not
  // on the key left of Z, which US keyboards do not have.
  EXPECT_THAT(layout->Lookup("Backslash", Level::kApl), Optional(Eq("⊢")));
  EXPECT_THAT(layout->Lookup("Backslash", Level::kAplShift),
              Optional(Eq("⊣")));
  EXPECT_EQ(layout->Lookup("IntlBackslash", Level::kApl), std::nullopt);
  EXPECT_EQ(layout->Lookup("IntlBackslash", Level::kAplShift), std::nullopt);
}

TEST(LayoutTest, EnUsMatchesEnGbOnSharedKeys) {
  const Layout* us = Layout::Get("en-US");
  const Layout* gb = Layout::Get("en-GB");
  ASSERT_NE(us, nullptr);
  ASSERT_NE(gb, nullptr);
  for (const std::string_view code :
       {"Backquote", "Digit1",    "Digit2",      "Digit3",       "Digit4",
        "Digit5",    "Digit6",    "Digit7",      "Digit8",       "Digit9",
        "Digit0",    "Minus",     "Equal",       "KeyQ",         "KeyW",
        "KeyE",      "KeyR",      "KeyT",        "KeyY",         "KeyU",
        "KeyI",      "KeyO",      "KeyP",        "BracketLeft",  "BracketRight",
        "KeyA",      "KeyS",      "KeyD",        "KeyF",         "KeyG",
        "KeyH",      "KeyJ",      "KeyK",        "KeyL",         "Semicolon",
        "Quote",     "KeyZ",      "KeyX",        "KeyC",         "KeyV",
        "KeyB",      "KeyN",      "KeyM",        "Comma",        "Period",
        "Slash"}) {
    EXPECT_TRUE(us->Lookup(code, Level::kApl).has_value()) << code;
    EXPECT_EQ(us->Lookup(code, Level::kApl), gb->Lookup(code, Level::kApl))
        << code;
    EXPECT_EQ(us->Lookup(code, Level::kAplShift),
              gb->Lookup(code, Level::kAplShift))
        << code;
  }
}

TEST(LayoutTest, EveryLocaleHasALayout) {
  ASSERT_FALSE(Layout::Locales().empty());
  for (const std::string_view locale : Layout::Locales()) {
    EXPECT_NE(Layout::Get(locale), nullptr) << locale;
  }
}

TEST(LayoutTest, DisplayName) {
  EXPECT_EQ(Layout::DisplayName("en-GB"), "UK");
  EXPECT_EQ(Layout::DisplayName("en-US"), "US");
  EXPECT_EQ(Layout::DisplayName("xx-XX"), "xx-XX");
  for (const std::string_view locale : Layout::Locales()) {
    EXPECT_NE(Layout::DisplayName(locale), locale) << locale;
  }
}

}  // namespace
}  // namespace apl
}  // namespace mozc
