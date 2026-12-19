// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// An APL shifting layout: which glyph each physical key gives when the APL
// shift key is held, alone or with Shift.
//
// Layouts are data, not code (PLAN.md §3.4). Each locale has one TSV file in
// data/apl/; see data/apl/en_GB.tsv for the format. Keys are identified by
// their W3C KeyboardEvent.code name, as carried in
// commands::KeyEvent::physical_key, so a layout is independent of the user's
// OS keyboard layout.

#ifndef MOZC_APL_LAYOUT_H_
#define MOZC_APL_LAYOUT_H_

#include <cstddef>
#include <optional>
#include <string>

#include "absl/container/flat_hash_map.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"

namespace mozc {
namespace apl {

// The settings dialogs' label for the layout choice, and its tooltip. The
// choice is where the glyphs sit on the physical keys; it does not change the
// keyboard layout plain keys type with.
inline constexpr absl::string_view kLayoutLabel = "APL key positions";
inline constexpr absl::string_view kLayoutHelp =
    "Where the APL glyphs sit on your keys. UK puts \u22A2 and \u22A3 on the "
    "extra key left of Z, as on UK and most European keyboards; US puts them "
    "on the backslash key. Every other glyph is in the same place on both. "
    "This does not change the keyboard layout you type with.";

class Layout {
 public:
  // The level a glyph is typed at.
  enum class Level {
    kApl,       // APL shift key held.
    kAplShift,  // APL shift key and Shift held.
  };

  // Parses a layout TSV. Fails, naming the line, on an unknown key code, a
  // duplicate key code, a row without any glyph, or a glyph cell that is not
  // exactly one Unicode character. Comment lines ("#...") and blank lines are
  // skipped, and columns after the third are ignored.
  static absl::StatusOr<Layout> Parse(absl::string_view tsv);

  // Returns the built-in layout for |locale| (e.g. "en-GB"), or nullptr if
  // there is none. The returned object lives for the whole process.
  static const Layout* Get(absl::string_view locale);

  // The locales that have a built-in layout, for the settings dialogs.
  static absl::Span<const absl::string_view> Locales();

  // The name the settings dialogs show for |locale|: "UK" for "en-GB", "US"
  // for "en-US", otherwise |locale| itself. The stored value stays the locale.
  static absl::string_view DisplayName(absl::string_view locale);

  // Returns the glyph on the physical key |code| at |level|, or std::nullopt
  // if the layout has none.
  std::optional<absl::string_view> Lookup(absl::string_view code,
                                          Level level) const;

  // Number of physical keys with at least one glyph.
  size_t size() const { return entries_.size(); }

 private:
  struct Entry {
    std::string apl;        // Empty if the level has no glyph.
    std::string apl_shift;  // Empty if the level has no glyph.
  };

  absl::flat_hash_map<std::string, Entry> entries_;
};

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_LAYOUT_H_
