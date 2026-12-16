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


#include "win32/aplime/layout_check.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/functional/function_ref.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "apl/settings.h"
#include "base/dom_code.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

bool Contains(const std::vector<uint16_t>& list, uint16_t value) {
  return std::find(list.begin(), list.end(), value) != list.end();
}

std::string LanguageName(const LanguageEntry& language) {
  if (language.display_name.empty()) {
    return language.tag;
  }
  return absl::StrCat(language.display_name, " (", language.tag, ")");
}

std::string KeyboardName(const LayoutTraits& traits, uint32_t klid) {
  if (traits.known && !traits.name.empty()) {
    return traits.name;
  }
  return absl::StrFormat("keyboard %08X", klid);
}

// Caches the traits of each layout.
class Layouts {
 public:
  explicit Layouts(absl::FunctionRef<LayoutTraits(uint32_t)> read)
      : read_(read) {}
  const LayoutTraits& Get(uint32_t klid) {
    auto it = cache_.find(klid);
    if (it == cache_.end()) {
      it = cache_.emplace(klid, read_(klid)).first;
    }
    return it->second;
  }

 private:
  absl::FunctionRef<LayoutTraits(uint32_t)> read_;
  absl::flat_hash_map<uint32_t, LayoutTraits> cache_;
};

// The layout's AltGr characters that the APL layout takes when Right Alt is
// an APL shift key: those on keys with a glyph at the same level.
std::vector<std::string> AltGrCharactersTaken(const LayoutTraits& traits,
                                              const apl::Layout& layout) {
  std::vector<std::string> taken;
  for (const AltGrCharacter& c : traits.altgr_characters) {
    const std::optional<absl::string_view> code =
        dom_code::FromWinScanCode(c.scan_code);
    if (!code.has_value() || c.text.empty()) {
      continue;
    }
    const apl::Layout::Level level =
        c.with_shift ? apl::Layout::Level::kAplShift : apl::Layout::Level::kApl;
    if (layout.Lookup(*code, level).has_value() &&
        std::find(taken.begin(), taken.end(), c.text) == taken.end()) {
      taken.push_back(c.text);
    }
  }
  return taken;
}

void CheckShiftKeys(const LanguageEntry& language, uint32_t klid,
                    const LayoutTraits& traits, const apl::Settings& settings,
                    const apl::Layout& layout, std::vector<Finding>* findings) {
  if (!traits.known) {
    return;
  }
  const std::string keyboard = KeyboardName(traits, klid);
  if (settings.shift_right_alt && traits.has_altgr) {
    const std::vector<std::string> taken = AltGrCharactersTaken(traits, layout);
    if (!taken.empty()) {
      std::string message = absl::StrCat(
          LanguageName(language), ", ", keyboard,
          " keyboard: Right Alt is AltGr on this keyboard and types ",
          absl::StrJoin(taken, " "),
          ". With Right Alt as an APL shift key, those keys type APL "
          "instead.");
      if (!settings.shift_right_ctrl && !traits.right_ctrl_taken) {
        absl::StrAppend(&message,
                        " Right Ctrl is free on this keyboard; choose it "
                        "instead.");
      }
      findings->push_back({Finding::Kind::kShiftKeyUsedByLayout, language.tag,
                           std::move(message)});
    }
  }
  if (settings.shift_right_ctrl && traits.right_ctrl_taken) {
    std::string message = absl::StrCat(
        LanguageName(language), ", ", keyboard,
        " keyboard: this keyboard uses Right Ctrl for its own characters, so "
        "Right Ctrl chords type those and not APL.");
    if (!traits.has_altgr) {
      absl::StrAppend(&message, " Right Alt is free on this keyboard.");
    } else {
      absl::StrAppend(&message,
                      " Its Right Alt is AltGr too. Choose Left Ctrl or the "
                      "Windows key instead (each then types APL in place of "
                      "its own shortcuts), or use another keyboard for this "
                      "language.");
    }
    findings->push_back({Finding::Kind::kShiftKeyUsedByLayout, language.tag,
                         std::move(message)});
  }
}

}  // namespace

uint32_t FollowedKeyboard(const LanguageEntry& language) {
  if (language.keyboards.empty()) {
    return 0;
  }
  return *std::min_element(language.keyboards.begin(),
                           language.keyboards.end());
}

std::vector<Finding> CheckKeyboardSetup(
    const KeyboardSetup& setup, const apl::Settings& settings,
    absl::FunctionRef<LayoutTraits(uint32_t klid)> read_layout) {
  std::vector<Finding> findings;
  Layouts layouts(read_layout);
  const apl::Layout* apl_layout =
      settings.layout.empty() ? nullptr : apl::Layout::Get(settings.layout);

  for (const LanguageEntry& language : setup.languages) {
    const std::string name = LanguageName(language);
    const uint32_t followed = FollowedKeyboard(language);
    if (!Contains(setup.registered, language.langid)) {
      findings.push_back(
          {Finding::Kind::kNoImeForLanguage, language.tag,
           absl::StrCat(name,
                        ": the APL IME is not registered for this language, "
                        "so it is not offered under it in Win+Space.")});
      continue;
    }

    if (language.ime_listed) {
      const std::string own =
          followed == 0 ? std::string("its own keyboard")
                        : KeyboardName(layouts.Get(followed), followed);
      // The placeholder takes the main slot when US sorts first.
      const bool on_us = followed == 0 || followed > kUsKeyboard;
      findings.push_back(
          {Finding::Kind::kImeInKeyboardList, language.tag,
           absl::StrCat(name, ": the APL IME is in the keyboard list, so "
                              "Windows ",
                        on_us ? "has put" : "may put",
                        " it on the US layout, and plain typing with it "
                        "follows US instead of ",
                        own,
                        ". Repair takes it out of the list; it stays in "
                        "Win+Space.")});
    } else if (Contains(setup.switched_off, language.langid)) {
      findings.push_back(
          {Finding::Kind::kImeSwitchedOff, language.tag,
           absl::StrCat(name,
                        ": the APL IME is switched off for you, so it is not "
                        "in Win+Space. Repair switches it on.")});
    }

    if (language.keyboards.size() > 1) {
      std::vector<std::string> names;
      for (uint32_t klid : language.keyboards) {
        names.push_back(KeyboardName(layouts.Get(klid), klid));
      }
      findings.push_back(
          {Finding::Kind::kTwoKeyboards, language.tag,
           absl::StrCat(name, " has ", language.keyboards.size(),
                        " keyboards (", absl::StrJoin(names, ", "),
                        "). Under it the APL IME always types plain "
                        "characters with ",
                        KeyboardName(layouts.Get(followed), followed),
                        ", whichever keyboard you used last. To use APL with "
                        "each, put each keyboard under its own language.")});
    }

    if (apl_layout != nullptr && followed != 0) {
      CheckShiftKeys(language, followed, layouts.Get(followed), settings,
                     *apl_layout, &findings);
    }
  }

  if (settings.shift_meta) {
    findings.push_back(
        {Finding::Kind::kWindowsKeyTaken, "",
         "Windows key: Windows keeps many Windows-key chords for itself "
         "(Win+R, Win+E, Win+L and others), and those never reach the APL "
         "IME. Right Ctrl is the recommended APL shift key."});
  }
  return findings;
}

std::vector<Finding> CheckKeyboard(KeyboardSystem& system,
                                   const apl::Settings& settings) {
  const KeyboardSetup setup = system.ReadSetup();
  return CheckKeyboardSetup(setup, settings, [&system](uint32_t klid) {
    return system.ReadLayout(klid);
  });
}

bool AnyRepairable(const std::vector<Finding>& findings) {
  return std::any_of(findings.begin(), findings.end(),
                     [](const Finding& f) { return f.repairable(); });
}

bool RepairKeyboard(KeyboardSystem& system, std::vector<std::string>* log) {
  const KeyboardSetup setup = system.ReadSetup();
  bool ok = true;
  auto run = [&](absl::string_view what, const LanguageEntry& language,
                 bool result) {
    if (log != nullptr) {
      log->push_back(absl::StrFormat("%s %s: %s", what, LanguageName(language),
                                     result ? "done" : "failed"));
    }
    ok = ok && result;
  };
  for (const LanguageEntry& language : setup.languages) {
    if (!Contains(setup.registered, language.langid)) {
      continue;
    }
    if (language.ime_listed) {
      run("Take the APL IME out of the keyboard list of", language,
          system.RemoveImeFromKeyboardList(language.langid));
      // Taking it out of the list also switches it off for the person.
      run("Switch the APL IME on for", language,
          system.SwitchImeOn(language.langid));
    } else if (Contains(setup.switched_off, language.langid)) {
      run("Switch the APL IME on for", language,
          system.SwitchImeOn(language.langid));
    }
  }
  return ok;
}

}  // namespace aplime
}  // namespace win32
}  // namespace mozc
