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

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "unix/ibus/main.h"

namespace mozc {
namespace ibus {
namespace {

// Replaces what cannot be part of an XKB layout name with '_'.
std::string NormalizeLayout(std::string_view layout) {
  std::string output(layout);
  for (char& c : output) {
    const bool allowed = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                         (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                         c == '/';
    if (!allowed) {
      c = '_';
    }
  }
  return output;
}

std::string EscapeXmlValue(std::string_view value) {
  std::string output;
  output.reserve(value.size());
  for (const char c : value) {
    switch (c) {
      case '&':
        output += "&amp;";
        break;
      case '<':
        output += "&lt;";
        break;
      case '>':
        output += "&gt;";
        break;
      case '"':
        output += "&quot;";
        break;
      case '\'':
        output += "&apos;";
        break;
      default:
        output += c;
        break;
    }
  }
  return output;
}

void AppendElement(std::string_view name, std::string_view value,
                   std::string* output) {
  output->append("  <").append(name).append(">");
  output->append(EscapeXmlValue(value));
  output->append("</").append(name).append(">\n");
}

}  // namespace

IbusConfig::IbusConfig() {
  // "default" keeps the XKB layout that is already active, so this engine
  // works on top of any keyboard layout.
  engines_.push_back({.name = "apl-ime",
                      .longname = "APL IME",
                      .layout = "default",
                      .symbol = "⍺",
                      .language = kEngineLanguage});
}

void IbusConfig::AddEngines(const std::vector<Engine>& engines) {
  for (const Engine& engine : engines) {
    const bool taken =
        std::any_of(engines_.begin(), engines_.end(),
                    [&](const Engine& e) { return e.name == engine.name; });
    if (taken) {
      continue;
    }
    Engine added = engine;
    added.layout = NormalizeLayout(added.layout);
    added.layout_variant = NormalizeLayout(added.layout_variant);
    added.layout_option = NormalizeLayout(added.layout_option);
    engines_.push_back(std::move(added));
  }
}

std::string IbusConfig::GetEnginesXml() const {
  std::string output = "<engines>\n";
  for (const Engine& engine : engines_) {
    output += "<engine>\n";
    AppendElement("description", kEngineDescription, &output);
    AppendElement("language", engine.language, &output);
    AppendElement("icon", kEngineIcon, &output);
    AppendElement("rank", std::to_string(engine.rank), &output);
    AppendElement("icon_prop_key", kEngineIcon_prop_key, &output);
    AppendElement("symbol", engine.symbol, &output);
    AppendElement("setup", kEngineSetup, &output);
    AppendElement("name", engine.name, &output);
    AppendElement("longname", engine.longname, &output);
    AppendElement("layout", engine.layout, &output);
    AppendElement("layout_variant", engine.layout_variant, &output);
    AppendElement("layout_option", engine.layout_option, &output);
    output += "</engine>\n";
  }
  output += "</engines>\n";
  return output;
}

}  // namespace ibus
}  // namespace mozc
