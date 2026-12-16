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
