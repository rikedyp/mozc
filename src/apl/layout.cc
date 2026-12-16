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

#include "apl/layout.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/no_destructor.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "base/dom_code.h"
#include "base/strings/unicode.h"

namespace mozc {
namespace apl {
namespace {

// Defines absl::string_view kEnGbLayoutTsv.
#include "apl/en_gb_layout_tsv.inc"
// Defines absl::string_view kEnUsLayoutTsv.
#include "apl/en_us_layout_tsv.inc"

// Parses a built-in layout. Returns std::nullopt, after logging, if the
// embedded data is invalid.
std::optional<Layout> ParseBuiltIn(absl::string_view locale,
                                   absl::string_view tsv) {
  absl::StatusOr<Layout> layout = Layout::Parse(tsv);
  if (!layout.ok()) {
    LOG(DFATAL) << "Built-in " << locale
                << " APL layout is invalid: " << layout.status();
    return std::nullopt;
  }
  return *std::move(layout);
}

// Checks one glyph cell. An empty cell is allowed and means "no glyph".
absl::Status CheckGlyph(absl::string_view glyph, size_t line_number) {
  if (glyph.empty()) {
    return absl::OkStatus();
  }
  if (!strings::IsValidUtf8(glyph) || strings::CharsLen(glyph) != 1) {
    return absl::InvalidArgumentError(
        absl::StrCat("line ", line_number, ": glyph \"", glyph,
                     "\" is not exactly one Unicode character"));
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<Layout> Layout::Parse(absl::string_view tsv) {
  Layout layout;
  size_t line_number = 0;
  for (absl::string_view line : absl::StrSplit(tsv, '\n')) {
    ++line_number;
    if (line.ends_with('\r')) {
      line.remove_suffix(1);
    }
    if (line.empty() || line.starts_with('#')) {
      continue;
    }

    const std::vector<absl::string_view> cells = absl::StrSplit(line, '\t');
    const absl::string_view code = cells[0];
    if (!dom_code::IsValidCode(code)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "line ", line_number, ": \"", code, "\" is not a W3C key code"));
    }
    const absl::string_view apl = cells.size() > 1 ? cells[1] : "";
    const absl::string_view apl_shift = cells.size() > 2 ? cells[2] : "";
    if (absl::Status status = CheckGlyph(apl, line_number); !status.ok()) {
      return status;
    }
    if (absl::Status status = CheckGlyph(apl_shift, line_number);
        !status.ok()) {
      return status;
    }
    if (apl.empty() && apl_shift.empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat("line ", line_number, ": \"", code, "\" has no glyph"));
    }

    const bool inserted =
        layout.entries_
            .try_emplace(std::string(code),
                         Entry{std::string(apl), std::string(apl_shift)})
            .second;
    if (!inserted) {
      return absl::InvalidArgumentError(absl::StrCat(
          "line ", line_number, ": duplicate key code \"", code, "\""));
    }
  }
  return layout;
}

const Layout* Layout::Get(absl::string_view locale) {
  if (locale == "en-GB") {
    static const absl::NoDestructor<std::optional<Layout>> kEnGb(
        ParseBuiltIn("en-GB", kEnGbLayoutTsv));
    return kEnGb->has_value() ? &**kEnGb : nullptr;
  }
  if (locale == "en-US") {
    static const absl::NoDestructor<std::optional<Layout>> kEnUs(
        ParseBuiltIn("en-US", kEnUsLayoutTsv));
    return kEnUs->has_value() ? &**kEnUs : nullptr;
  }
  return nullptr;
}

absl::Span<const absl::string_view> Layout::Locales() {
  static constexpr absl::string_view kLocales[] = {"en-GB", "en-US"};
  return kLocales;
}

absl::string_view Layout::DisplayName(absl::string_view locale) {
  if (locale == "en-GB") return "UK";
  if (locale == "en-US") return "US";
  return locale;
}

std::optional<absl::string_view> Layout::Lookup(absl::string_view code,
                                                Level level) const {
  const auto it = entries_.find(code);
  if (it == entries_.end()) {
    return std::nullopt;
  }
  const std::string& glyph =
      level == Level::kApl ? it->second.apl : it->second.apl_shift;
  if (glyph.empty()) {
    return std::nullopt;
  }
  return glyph;
}

}  // namespace apl
}  // namespace mozc
