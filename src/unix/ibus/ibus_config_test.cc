// Copyright 2010-2021, Google Inc.
// Copyright 2026, Dyalog Ltd.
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

#include "unix/ibus/ibus_config.h"

#include <cstddef>
#include <string>

#include "testing/gunit.h"
#include "unix/ibus/main.h"

namespace mozc {
namespace ibus {
namespace {

TEST(IbusConfigTest, BuiltInEngine) {
  // The icon and settings dialog paths depend on the install prefix in
  // config.bzl, so they are taken from the generated main.h instead of being
  // spelled out.
  const std::string expected_xml = std::string(R"(<engines>
<engine>
  <description>APL IME (APL Input Method)</description>
  <language>en</language>
  <icon>)") + kEngineIcon + R"(</icon>
  <rank>0</rank>
  <icon_prop_key>InputMode</icon_prop_key>
  <symbol>⍺</symbol>
  <setup>)" + kEngineSetup + R"(</setup>
  <name>apl-ime</name>
  <longname>APL IME</longname>
  <layout>default</layout>
  <layout_variant></layout_variant>
  <layout_option></layout_option>
</engine>
</engines>
)";
  EXPECT_EQ(IbusConfig().GetEnginesXml(), expected_xml);
  EXPECT_EQ(std::string(kEngineSetup), "/opt/aplime/lib/aplime-setup");
}

TEST(IbusConfigTest, NormalizeLayout) {
  IbusConfig config;
  config.AddEngines({{.name = "x",
                      .layout = "nec_vndr/jp",
                      .layout_variant = "Hello World!",
                      .layout_option = "09AZaz!@#$%^&*()_+|;-"}});
  ASSERT_EQ(config.engines().size(), 2);
  EXPECT_EQ(config.engines()[1].layout, "nec_vndr/jp");
  EXPECT_EQ(config.engines()[1].layout_variant, "Hello_World_");
  EXPECT_EQ(config.engines()[1].layout_option, "09AZaz______________-");
}

TEST(IbusConfigTest, ATakenNameIsSkipped) {
  IbusConfig config;
  config.AddEngines({{.name = "a", .longname = "first"},
                     {.name = "apl-ime", .longname = "second"},
                     {.name = "a", .longname = "third"}});
  ASSERT_EQ(config.engines().size(), 2);
  EXPECT_EQ(config.engines()[0].longname, "APL IME");
  EXPECT_EQ(config.engines()[1].longname, "first");
}

TEST(IbusConfigTest, ValuesAreEscaped) {
  IbusConfig config;
  config.AddEngines({{.name = "a", .longname = "'&'", .language = "<\"x\">"}});
  const std::string xml = config.GetEnginesXml();
  EXPECT_NE(xml.find("<longname>&apos;&amp;&apos;</longname>"),
            std::string::npos)
      << xml;
  EXPECT_NE(xml.find("<language>&lt;&quot;x&quot;&gt;</language>"),
            std::string::npos)
      << xml;
}

}  // namespace
}  // namespace ibus
}  // namespace mozc
