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

#include "unix/ibus/xkb_layouts.h"

#include <string>
#include <vector>

#include "absl/strings/string_view.h"
#include "testing/gunit.h"
#include "unix/ibus/ibus_config.h"
#include "unix/ibus/ibus_config.pb.h"

namespace mozc {
namespace ibus {
namespace {

// A cut-down evdev.xml, in its format.
constexpr absl::string_view kRules = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE xkbConfigRegistry SYSTEM "xkb.dtd">
<xkbConfigRegistry version="1.1">
  <modelList>
    <model>
      <configItem>
        <name>pc105</name>
        <description>Generic 105-key PC</description>
        <vendor>Generic</vendor>
      </configItem>
    </model>
  </modelList>
  <layoutList>
    <layout>
      <configItem>
        <name>ca</name>
        <!-- Keyboard indicator for French layouts -->
        <shortDescription>fr</shortDescription>
        <description>French (Canada)</description>
        <countryList>
          <iso3166Id>CA</iso3166Id>
        </countryList>
        <languageList>
          <iso639Id>fra</iso639Id>
        </languageList>
      </configItem>
      <variantList>
        <variant>
          <configItem>
            <name>multix</name>
            <description>Canadian (CSA)</description>
          </configItem>
        </variant>
        <variant>
          <configItem>
            <name>eng</name>
            <shortDescription>en</shortDescription>
            <description>English (Canada)</description>
            <languageList>
              <iso639Id>eng</iso639Id>
            </languageList>
          </configItem>
        </variant>
      </variantList>
    </layout>
    <layout>
      <configItem popularity="exotic">
        <name>gb</name>
        <shortDescription>en</shortDescription>
        <description>English (UK)</description>
        <languageList><iso639Id>eng</iso639Id></languageList>
      </configItem>
      <variantList>
        <variant>
          <configItem>
            <name>gla</name>
            <shortDescription>gd</shortDescription>
            <description>Scottish Gaelic</description>
            <languageList>
              <iso639Id>eng</iso639Id>
              <iso639Id>gla</iso639Id>
            </languageList>
          </configItem>
        </variant>
      </variantList>
    </layout>
    <layout>
      <configItem>
        <name>de</name>
        <shortDescription>de</shortDescription>
        <description>German</description>
        <languageList><iso639Id>ger</iso639Id></languageList>
      </configItem>
      <variantList/>
    </layout>
    <layout>
      <configItem>
        <name>brai</name>
        <shortDescription>brl</shortDescription>
        <description>Braille</description>
      </configItem>
    </layout>
    <layout>
      <configItem>
        <name>us</name>
        <shortDescription>EN</shortDescription>
        <description>English (US, Ins &amp; Del)</description>
        <languageList><iso639Id>eng</iso639Id></languageList>
      </configItem>
    </layout>
  </layoutList>
  <optionList>
    <group allowMultipleSelection="true">
      <configItem>
        <name>grp</name>
        <description>Switching to another layout</description>
      </configItem>
      <option>
        <configItem>
          <name>grp:win_space_toggle</name>
          <description>Win+Space</description>
        </configItem>
      </option>
    </group>
  </optionList>
</xkbConfigRegistry>
)";

std::string FakeLanguageName(absl::string_view code) {
  if (code == "fr") return "French";
  if (code == "en") return "English";
  if (code == "de") return "German";
  if (code == "gd") return "Scottish Gaelic";
  return "Other";
}

TEST(XkbLayoutsTest, ParseXkbRules) {
  const std::vector<XkbLayout> layouts = ParseXkbRules(kRules);
  const std::vector<XkbLayout> expected = {
      {"ca", "", "fr", "French (Canada)", {"fra"}},
      {"ca", "multix", "fr", "Canadian (CSA)", {"fra"}},
      {"ca", "eng", "en", "English (Canada)", {"eng"}},
      {"gb", "", "en", "English (UK)", {"eng"}},
      {"gb", "gla", "gd", "Scottish Gaelic", {"eng", "gla"}},
      {"de", "", "de", "German", {"ger"}},
      {"brai", "", "brl", "Braille", {}},
      {"us", "", "EN", "English (US, Ins & Del)", {"eng"}},
  };
  EXPECT_EQ(layouts, expected);
}

TEST(XkbLayoutsTest, ParseXkbRulesMalformed) {
  EXPECT_TRUE(ParseXkbRules("").empty());
  EXPECT_TRUE(ParseXkbRules("<layoutList><layout>").empty());
  EXPECT_TRUE(ParseXkbRules("not xml").empty());
}

TEST(XkbLayoutsTest, IbusLanguageCode) {
  EXPECT_EQ(IbusLanguageCode("fra"), "fr");  // ISO 639-2/T
  EXPECT_EQ(IbusLanguageCode("fre"), "fr");  // ISO 639-2/B
  EXPECT_EQ(IbusLanguageCode("eng"), "en");
  EXPECT_EQ(IbusLanguageCode("deu"), "de");
  EXPECT_EQ(IbusLanguageCode("ger"), "de");
  EXPECT_EQ(IbusLanguageCode("gla"), "gd");
  EXPECT_EQ(IbusLanguageCode("zul"), "zu");  // the last entry
  EXPECT_EQ(IbusLanguageCode("aar"), "aa");  // the first entry
  // No ISO 639-1 code: kept, as in IBus's simple.xml.
  EXPECT_EQ(IbusLanguageCode("chr"), "chr");
  EXPECT_EQ(IbusLanguageCode("hbs"), "hbs");
  EXPECT_EQ(IbusLanguageCode(""), "");
}

TEST(XkbLayoutsTest, AplLongname) {
  struct Case {
    absl::string_view description;
    absl::string_view language;
    absl::string_view longname;
  };
  constexpr Case kCases[] = {
      // The description starts with the language GNOME shows: dropped.
      {"French (Canada)", "French", "Canada, APL"},
      {"English (US)", "English", "US, APL"},
      {"German", "German", "APL"},
      {"English (US, intl., with dead keys)", "English",
       "US, intl., with dead keys, APL"},
      {"English (intl., with AltGr dead keys)", "English",
       "intl., with AltGr dead keys, APL"},
      {"Scottish Gaelic", "Scottish Gaelic", "APL"},
      {"french (Canada)", "French", "Canada, APL"},
      // Another name than the language's: kept, without nested parentheses.
      {"Canadian (CSA)", "French", "Canadian, CSA, APL"},
      {"Bangla (India, Probhat)", "Bengali", "Bangla, India, Probhat, APL"},
      {"Indian", "Hindi", "Indian, APL"},
      {"Serbo-Croatian (US)", "English", "Serbo-Croatian, US, APL"},
      {"Polish (British keyboard)", "Polish", "British keyboard, APL"},
      // A language IBus does not know.
      {"French (Canada)", "Other", "French, Canada, APL"},
      // Parentheses that do not close the description are part of the head.
      {"Tamil (TamilNet '99) extra", "Tamil", "Tamil (TamilNet '99) extra, APL"},
      {"English ()", "English", "APL"},
      {"", "English", "APL"},
  };
  for (const Case& c : kCases) {
    EXPECT_EQ(AplLongname(c.description, c.language), c.longname)
        << c.description << " / " << c.language;
  }
}

TEST(XkbLayoutsTest, AplSymbolAndName) {
  EXPECT_EQ(AplSymbol("fr"), "frᴬᴾᴸ");
  EXPECT_EQ(AplSymbol("EN"), "enᴬᴾᴸ");
  EXPECT_EQ(AplSymbol("my-zwg"), "my-zwgᴬᴾᴸ");
  EXPECT_EQ(AplSymbol("fr"), "frᴬᴾᴸ");
  EXPECT_EQ(AplEngineName("ca", ""), "apl-ime:ca");
  EXPECT_EQ(AplEngineName("ca", "multix"), "apl-ime:ca:multix");
  EXPECT_EQ(AplEngineName("us", "dvorak-alt-intl"),
            "apl-ime:us:dvorak-alt-intl");
}

TEST(XkbLayoutsTest, AplLayoutEngines) {
  const std::vector<Engine> engines =
      AplLayoutEngines(ParseXkbRules(kRules), FakeLanguageName);
  struct Expected {
    absl::string_view name, longname, layout, variant, symbol, language;
  };
  constexpr Expected kExpected[] = {
      {"apl-ime:ca", "Canada, APL", "ca", "", "frᴬᴾᴸ", "fr"},
      {"apl-ime:ca:multix", "Canadian, CSA, APL", "ca", "multix", "frᴬᴾᴸ",
       "fr"},
      {"apl-ime:ca:eng", "Canada, APL", "ca", "eng", "enᴬᴾᴸ", "en"},
      {"apl-ime:gb", "UK, APL", "gb", "", "enᴬᴾᴸ", "en"},
      // Listed under the language the description names, not the first one.
      {"apl-ime:gb:gla", "APL", "gb", "gla", "gdᴬᴾᴸ", "gd"},
      {"apl-ime:de", "APL", "de", "", "deᴬᴾᴸ", "de"},
      // brai has no language: left out.
      {"apl-ime:us", "US, Ins & Del, APL", "us", "", "enᴬᴾᴸ", "en"},
  };
  ASSERT_EQ(engines.size(), std::size(kExpected));
  for (size_t i = 0; i < engines.size(); ++i) {
    const Engine& engine = engines[i];
    const Expected& want = kExpected[i];
    EXPECT_EQ(engine.name(), want.name);
    EXPECT_EQ(engine.longname(), want.longname) << want.name;
    EXPECT_EQ(engine.layout(), want.layout) << want.name;
    EXPECT_EQ(engine.layout_variant(), want.variant) << want.name;
    EXPECT_EQ(engine.layout_option(), "") << want.name;
    EXPECT_EQ(engine.symbol(), want.symbol) << want.name;
    EXPECT_EQ(engine.language(), want.language) << want.name;
    EXPECT_EQ(engine.rank(), 0) << want.name;
  }
}

TEST(XkbLayoutsTest, SystemLayoutEnginesWithoutFile) {
  EXPECT_TRUE(SystemLayoutEngines(true, "/nonexistent/evdev.xml").empty());
}

// The --xml output: the configured engines first, then one per layout, and
// an engine of the user's file is not listed twice.
TEST(XkbLayoutsTest, EnginesXml) {
  IbusConfig config;
  ASSERT_TRUE(config.LoadConfig(R"(engines {
  name : "apl-ime"
  longname : "APL IME"
  layout : "default"
  rank : 0
  symbol : "⍺"
}
engines {
  name : "apl-ime:de"
  longname : "Mine"
  layout : "de"
}
)"));
  config.AddEngines(AplLayoutEngines(ParseXkbRules(kRules), FakeLanguageName));
  const ibus::Config& proto = config.GetConfig();
  ASSERT_EQ(proto.engines_size(), 8);
  EXPECT_EQ(proto.engines(0).name(), "apl-ime");
  EXPECT_EQ(proto.engines(1).name(), "apl-ime:de");
  EXPECT_EQ(proto.engines(1).longname(), "Mine");
  EXPECT_EQ(proto.engines(2).name(), "apl-ime:ca");

  const std::string& xml = config.GetEnginesXml();
  EXPECT_NE(xml.find("  <name>apl-ime</name>\n"
                     "  <longname>APL IME</longname>\n"
                     "  <layout>default</layout>\n"),
            std::string::npos);
  EXPECT_NE(xml.find("  <language>fr</language>\n"), std::string::npos);
  EXPECT_NE(xml.find("  <symbol>frᴬᴾᴸ</symbol>\n"), std::string::npos);
  EXPECT_NE(xml.find("  <name>apl-ime:ca:multix</name>\n"
                     "  <longname>Canadian, CSA, APL</longname>\n"
                     "  <layout>ca</layout>\n"
                     "  <layout_variant>multix</layout_variant>\n"),
            std::string::npos);
  EXPECT_NE(xml.find("<longname>US, Ins &amp; Del, APL</longname>"),
            std::string::npos);
  EXPECT_EQ(xml.find("<name>apl-ime:de</name>"),
            xml.rfind("<name>apl-ime:de</name>"));
}

}  // namespace
}  // namespace ibus
}  // namespace mozc
