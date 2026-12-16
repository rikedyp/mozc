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


// The keyboard layout check of the settings program.
//
// An IME on Windows has no keyboard layout of its own: it types plain
// characters with the layout in its language's main slot. If the IME gets
// into a language's keyboard list (the installer's InstallLayoutOrTip call,
// Set-WinUserLanguageList, or any keyboard change in Settings), Windows gives
// it a hidden US placeholder there, and plain typing turns US. The check
// reads the person's keyboard setup, reports that and the other arrangements
// the IME cannot serve, and runs the repair that applies. It warns and
// explains; it never blocks anything.
//
// The rules are here, without Windows headers, so that they can be tested
// with a fake KeyboardSystem; windows_keyboard.h reads the real setup.

#ifndef MOZC_WIN32_APLIME_LAYOUT_CHECK_H_
#define MOZC_WIN32_APLIME_LAYOUT_CHECK_H_

#include <cstdint>
#include <string>
#include <vector>

#include "absl/functional/function_ref.h"
#include "apl/settings.h"

namespace mozc {
namespace win32 {
namespace aplime {

// The US layout's identifier (KLID), which Windows uses as the placeholder.
inline constexpr uint32_t kUsKeyboard = 0x00000409;

// One language in the person's language list, as Windows stores it.
struct LanguageEntry {
  std::string tag;           // BCP 47, e.g. "en-GB".
  std::string display_name;  // e.g. "English (United Kingdom)"; may be empty.
  uint16_t langid = 0;       // e.g. 0x0809.
  // The keyboard layouts (KLIDs, e.g. 0x00000809) listed under it.
  std::vector<uint32_t> keyboards;
  // True if the IME itself is in its keyboard list.
  bool ime_listed = false;
};

struct KeyboardSetup {
  // The person's languages, in their order.
  std::vector<LanguageEntry> languages;
  // The languages the IME is registered for on this machine.
  std::vector<uint16_t> registered;
  // Registered languages that the IME is switched off for, for this person.
  std::vector<uint16_t> switched_off;
};

// A character that a keyboard layout types with AltGr on one key.
struct AltGrCharacter {
  uint16_t scan_code = 0;  // As dom_code::FromWinScanCode takes it.
  bool with_shift = false;  // Shift+AltGr rather than AltGr.
  std::string text;         // UTF-8.
};

// What a keyboard layout does with the keys that can be APL shift keys.
struct LayoutTraits {
  bool known = false;  // False if the layout could not be read.
  std::string name;    // e.g. "United Kingdom".
  bool has_altgr = false;  // Right Alt is AltGr.
  std::vector<AltGrCharacter> altgr_characters;
  // Right Ctrl is something other than Ctrl (Canadian Multilingual
  // Standard makes it a shift key for its own characters).
  bool right_ctrl_taken = false;
};

// Access to the keyboard setup. windows_keyboard.h has the real one.
class KeyboardSystem {
 public:
  virtual ~KeyboardSystem() = default;
  virtual KeyboardSetup ReadSetup() = 0;
  virtual LayoutTraits ReadLayout(uint32_t klid) = 0;
  // InstallLayoutOrTip with the uninstall flag, for the IME's profile in
  // |langid|: takes it out of the keyboard list and drops the placeholder.
  virtual bool RemoveImeFromKeyboardList(uint16_t langid) = 0;
  // EnableLanguageProfile for the IME's profile in |langid|.
  virtual bool SwitchImeOn(uint16_t langid) = 0;
};

struct Finding {
  enum class Kind {
    // The IME is in the keyboard list, so it may sit on US. Repairable.
    kImeInKeyboardList,
    // The IME is switched off for this person (e.g. after
    // Set-WinUserLanguageList without it). Repairable.
    kImeSwitchedOff,
    // A language in the list has no IME registered.
    kNoImeForLanguage,
    // One language holds two or more keyboards; the IME follows one.
    kTwoKeyboards,
    // A chosen APL shift key is one the layout uses itself.
    kShiftKeyUsedByLayout,
    // The Windows key is chosen, and Windows takes Windows-key chords.
    kWindowsKeyTaken,
  };
  Kind kind;
  std::string language;  // The language tag, or empty.
  std::string message;   // One or two English sentences for the dialog.

  bool repairable() const {
    return kind == Kind::kImeInKeyboardList || kind == Kind::kImeSwitchedOff;
  }
};

// The keyboard the IME types plain characters with in |language|, if it is
// not in the keyboard list: the one with the lowest layout identifier. 0 if
// the language has no keyboard.
uint32_t FollowedKeyboard(const LanguageEntry& language);

// Checks |setup| with |settings|. |read_layout| gives the traits of a
// keyboard layout; it is called at most once per layout.
std::vector<Finding> CheckKeyboardSetup(
    const KeyboardSetup& setup, const apl::Settings& settings,
    absl::FunctionRef<LayoutTraits(uint32_t klid)> read_layout);

// Reads the setup from |system| and checks it.
std::vector<Finding> CheckKeyboard(KeyboardSystem& system,
                                   const apl::Settings& settings);

bool AnyRepairable(const std::vector<Finding>& findings);

// Runs the repair wherever it applies: for each of the person's languages
// with the IME in its keyboard list, RemoveImeFromKeyboardList and then
// SwitchImeOn; for each registered language the IME is switched off for,
// SwitchImeOn. Appends one line per call to |log| (if not null). Returns
// false if any call failed.
bool RepairKeyboard(KeyboardSystem& system, std::vector<std::string>* log);

}  // namespace aplime
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_APLIME_LAYOUT_CHECK_H_
