// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


#include "win32/aplime/layout_check.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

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
  return language.display_name + " (" + language.tag + ")";
}

std::string KeyboardName(const LayoutTraits& traits, uint32_t klid) {
  if (traits.known && !traits.name.empty()) {
    return traits.name;
  }
  return std::format("keyboard {:08X}", klid);
}

// Caches the traits of each layout.
class Layouts {
 public:
  explicit Layouts(const std::function<LayoutTraits(uint32_t)>& read)
      : read_(read) {}
  const LayoutTraits& Get(uint32_t klid) {
    auto it = cache_.find(klid);
    if (it == cache_.end()) {
      it = cache_.emplace(klid, read_(klid)).first;
    }
    return it->second;
  }

 private:
  const std::function<LayoutTraits(uint32_t)>& read_;
  std::map<uint32_t, LayoutTraits> cache_;
};

// The layout's AltGr characters that the APL layout takes when Right Alt is
// an APL shift key: those on keys with a glyph at the same level.
std::vector<std::string> AltGrCharactersTaken(const LayoutTraits& traits,
                                              const apl::Layout& layout) {
  std::vector<std::string> taken;
  for (const AltGrCharacter& c : traits.altgr_characters) {
    const std::optional<std::string_view> code =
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
      std::string message = std::format(
          "{}, {} keyboard: Right Alt is AltGr on this keyboard and types {}. "
          "With Right Alt as an APL shift key, those keys type APL instead.",
          LanguageName(language), keyboard, Join(taken, " "));
      if (!settings.shift_right_ctrl && !traits.right_ctrl_taken) {
        message += " Right Ctrl is free on this keyboard; choose it instead.";
      }
      findings->push_back({Finding::Kind::kShiftKeyUsedByLayout, language.tag,
                           std::move(message)});
    }
  }
  if (settings.shift_right_ctrl && traits.right_ctrl_taken) {
    std::string message = std::format(
        "{}, {} keyboard: this keyboard uses Right Ctrl for its own "
        "characters, so Right Ctrl chords type those and not APL.",
        LanguageName(language), keyboard);
    if (!traits.has_altgr) {
      message += " Right Alt is free on this keyboard.";
    } else {
      message +=
          " Its Right Alt is AltGr too. Choose Left Ctrl instead (it then "
          "types APL in place of its own shortcuts), or use another keyboard "
          "for this language.";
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
    const std::function<LayoutTraits(uint32_t klid)>& read_layout) {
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
           name +
               ": the APL IME is not registered for this language, so it is "
               "not offered under it in Win+Space."});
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
           std::format(
               "{}: the APL IME is in the keyboard list, so Windows {} it on "
               "the US layout, and plain typing with it follows US instead of "
               "{}. Repair takes it out of the list; it stays in Win+Space.",
               name, on_us ? "has put" : "may put", own)});
    } else if (Contains(setup.switched_off, language.langid)) {
      findings.push_back(
          {Finding::Kind::kImeSwitchedOff, language.tag,
           name +
               ": the APL IME is switched off for you, so it is not in "
               "Win+Space. Repair switches it on."});
    }

    if (language.keyboards.size() > 1) {
      std::vector<std::string> names;
      for (uint32_t klid : language.keyboards) {
        names.push_back(KeyboardName(layouts.Get(klid), klid));
      }
      findings.push_back(
          {Finding::Kind::kTwoKeyboards, language.tag,
           std::format(
               "{} has {} keyboards ({}). Under it the APL IME always types "
               "plain characters with {}, whichever keyboard you used last. To "
               "use APL with each, put each keyboard under its own language.",
               name, language.keyboards.size(), Join(names, ", "),
               KeyboardName(layouts.Get(followed), followed))});
    }

    if (apl_layout != nullptr && followed != 0) {
      CheckShiftKeys(language, followed, layouts.Get(followed), settings,
                     *apl_layout, &findings);
    }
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

std::string Join(const std::vector<std::string>& parts,
                 std::string_view separator) {
  std::string joined;
  for (const std::string& part : parts) {
    if (&part != &parts.front()) {
      joined.append(separator);
    }
    joined.append(part);
  }
  return joined;
}

bool AnyRepairable(const std::vector<Finding>& findings) {
  return std::any_of(findings.begin(), findings.end(),
                     [](const Finding& f) { return f.repairable(); });
}

bool RepairKeyboard(KeyboardSystem& system, std::vector<std::string>* log) {
  const KeyboardSetup setup = system.ReadSetup();
  bool ok = true;
  auto run = [&](std::string_view what, const LanguageEntry& language,
                 bool result) {
    if (log != nullptr) {
      log->push_back(std::format("{} {}: {}", what, LanguageName(language),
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
