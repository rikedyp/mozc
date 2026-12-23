// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/layout.h"

#include <cassert>
#include <cstddef>
#include <expected>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "base/dom_code.h"
#include "base/strings/internal/utf8_internal.h"

namespace mozc {
namespace apl {
namespace {

// Defines std::string_view kEnGbLayoutTsv.
#include "apl/en_gb_layout_tsv.inc"
// Defines std::string_view kEnUsLayoutTsv.
#include "apl/en_us_layout_tsv.inc"

// Parses a built-in layout. Returns nullptr, after logging, if the embedded
// data is invalid. The layout is never deleted: other threads may still use it
// while the process exits.
const Layout* ParseBuiltIn(std::string_view locale, std::string_view tsv) {
  std::expected<Layout, std::string> layout = Layout::Parse(tsv);
  if (!layout.has_value()) {
    std::cerr << "Built-in " << locale
              << " APL layout is invalid: " << layout.error() << std::endl;
    assert(false && "a built-in APL layout is invalid");
    return nullptr;
  }
  return new Layout(*std::move(layout));
}

// The parts of |text| between the |separator|s. Always at least one.
std::vector<std::string_view> Split(std::string_view text, char separator) {
  std::vector<std::string_view> parts;
  size_t start = 0;
  for (size_t end; (end = text.find(separator, start)) != text.npos;
       start = end + 1) {
    parts.push_back(text.substr(start, end - start));
  }
  parts.push_back(text.substr(start));
  return parts;
}

// An error such as: line 3: duplicate key code "KeyQ"
std::unexpected<std::string> LineError(size_t line_number,
                                       std::string_view before,
                                       std::string_view quoted,
                                       std::string_view after) {
  std::string message = "line " + std::to_string(line_number) + ": ";
  message.append(before).append("\"").append(quoted).append("\"").append(after);
  return std::unexpected(std::move(message));
}

// Checks one glyph cell. An empty cell is allowed and means "no glyph".
bool IsGlyphOrEmpty(std::string_view glyph) {
  if (glyph.empty()) {
    return true;
  }
  const utf8_internal::DecodeResult first =
      utf8_internal::Decode(glyph.data(), glyph.data() + glyph.size());
  return first.ok() && first.bytes_seen() == glyph.size();
}

}  // namespace

std::expected<Layout, std::string> Layout::Parse(std::string_view tsv) {
  Layout layout;
  size_t line_number = 0;
  for (std::string_view line : Split(tsv, '\n')) {
    ++line_number;
    if (line.ends_with('\r')) {
      line.remove_suffix(1);
    }
    if (line.empty() || line.starts_with('#')) {
      continue;
    }

    const std::vector<std::string_view> cells = Split(line, '\t');
    const std::string_view code = cells[0];
    if (!dom_code::IsValidCode(code)) {
      return LineError(line_number, "", code, " is not a W3C key code");
    }
    const std::string_view apl = cells.size() > 1 ? cells[1] : "";
    const std::string_view apl_shift = cells.size() > 2 ? cells[2] : "";
    for (const std::string_view glyph : {apl, apl_shift}) {
      if (!IsGlyphOrEmpty(glyph)) {
        return LineError(line_number, "glyph ", glyph,
                         " is not exactly one Unicode character");
      }
    }
    if (apl.empty() && apl_shift.empty()) {
      return LineError(line_number, "", code, " has no glyph");
    }

    const bool inserted =
        layout.entries_
            .try_emplace(std::string(code),
                         Entry{std::string(apl), std::string(apl_shift)})
            .second;
    if (!inserted) {
      return LineError(line_number, "duplicate key code ", code, "");
    }
  }
  return layout;
}

const Layout* Layout::Get(std::string_view locale) {
  if (locale == "en-GB") {
    static const Layout* const kEnGb = ParseBuiltIn("en-GB", kEnGbLayoutTsv);
    return kEnGb;
  }
  if (locale == "en-US") {
    static const Layout* const kEnUs = ParseBuiltIn("en-US", kEnUsLayoutTsv);
    return kEnUs;
  }
  return nullptr;
}

std::span<const std::string_view> Layout::Locales() {
  static constexpr std::string_view kLocales[] = {"en-GB", "en-US"};
  return kLocales;
}

std::string_view Layout::DisplayName(std::string_view locale) {
  if (locale == "en-GB") return "UK";
  if (locale == "en-US") return "US";
  return locale;
}

std::optional<std::string_view> Layout::Lookup(std::string_view code,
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
