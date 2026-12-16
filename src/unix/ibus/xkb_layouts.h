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

// APL IME: one IBus engine per XKB keyboard layout. The layouts come from the
// XKB rules registry (evdev.xml), as IBus's own xkb:* engines do, and each
// engine is listed under its layout's language, so that a person can replace
// each plain layout in the desktop's input sources with its APL version.

#ifndef MOZC_UNIX_IBUS_XKB_LAYOUTS_H_
#define MOZC_UNIX_IBUS_XKB_LAYOUTS_H_

#include <string>
#include <vector>

#include "absl/functional/function_ref.h"
#include "absl/strings/string_view.h"
#include "unix/ibus/ibus_config.pb.h"

namespace mozc {
namespace ibus {

// The registry that IBus's simple.xml is generated from.
inline constexpr char kXkbRulesPath[] = "/usr/share/X11/xkb/rules/evdev.xml";

// A layout, or a variant of one, from the XKB rules registry.
struct XkbLayout {
  std::string layout;             // e.g. "ca"
  std::string variant;            // e.g. "multix"; empty for the layout itself
  std::string short_description;  // e.g. "fr"; a variant inherits its layout's
  std::string description;        // e.g. "Canadian (CSA)"
  // ISO 639-2/3 codes, e.g. {"fra"}. A variant without its own list inherits
  // its layout's.
  std::vector<std::string> languages;

  friend bool operator==(const XkbLayout&, const XkbLayout&) = default;
};

// Parses the XKB rules registry (evdev.xml). Returns the layouts and their
// variants in file order, or nothing if the XML is malformed.
std::vector<XkbLayout> ParseXkbRules(absl::string_view xml);

// The language code IBus uses for an ISO 639-2 or 639-3 code: the ISO 639-1
// code if there is one ("fra" and "fre" give "fr"), else the code itself
// ("chr"). This is what IBus's simple.xml generator does.
std::string IbusLanguageCode(absl::string_view iso639);

// The engine's longname. GNOME labels an IBus engine "<language> (<longname>)",
// so the layout description's language is dropped when it is the language the
// engine is listed under, and the rest of the description is kept without
// nested parentheses:
//   "French (Canada)", "French" -> "Canada, APL"   [French (Canada, APL)]
//   "German", "German"          -> "APL"           [German (APL)]
//   "Canadian (CSA)", "French"  -> "Canadian, CSA, APL"
std::string AplLongname(absl::string_view description,
                        absl::string_view language_name);

// The engine's symbol: the layout's short code in lower case and a
// superscript "APL", e.g. "frᴬᴾᴸ".
std::string AplSymbol(absl::string_view short_description);

// The engine's name, e.g. "apl-ime:ca" or "apl-ime:ca:multix". The names are
// stored in the desktop's input source settings, so they must not change.
// GNOME opens ibus-setup-<name up to the first ':'>.desktop for an engine's
// preferences, so every name starts with "apl-ime".
std::string AplEngineName(absl::string_view layout, absl::string_view variant);

// The English name of a language code as the desktop shows it, e.g. "French"
// for "fr". Production code uses ibus_get_untranslated_language_name().
using LanguageNameFn = absl::FunctionRef<std::string(absl::string_view code)>;

// One engine per layout and variant that has a language. Layouts without a
// language (e.g. Braille) are left out, as IBus leaves them out. Of a
// layout's languages, the one named by the description comes first, e.g.
// Scottish Gaelic for "Scottish Gaelic" on the gb layout; otherwise the first.
std::vector<Engine> AplLayoutEngines(const std::vector<XkbLayout>& layouts,
                                     LanguageNameFn language_name);

// AplLayoutEngines() for the system's registry at |rules_path|, with IBus's
// language names. Returns nothing if the file is missing or malformed.
// Loading the language names (iso-codes) takes about 0.2 s. Without them
// (|with_language_names| false) the engine names are the same, which is all
// the factory needs, but languages and longnames may differ.
std::vector<Engine> SystemLayoutEngines(bool with_language_names = true,
                                        const char* rules_path = kXkbRulesPath);

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_XKB_LAYOUTS_H_
