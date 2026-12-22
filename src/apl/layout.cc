// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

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
#include "base/strings/internal/utf8_internal.h"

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
  const utf8_internal::DecodeResult first =
      utf8_internal::Decode(glyph.data(), glyph.data() + glyph.size());
  if (!first.ok() || first.bytes_seen() != glyph.size()) {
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
