// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The APL IME core: the one place that decides what a key press does.
//
// Every frontend (the Windows text service, the macOS input method, the IBus
// engine) turns its platform's key event into a KeyInput, calls
// Core::HandleKey(), and carries out the Action it returns. The core holds no
// platform code, starts no process and talks to nothing; each frontend has
// its own Core.
//
// Chords are matched by the physical key, not by the character the person's
// keyboard layout gives, so the APL glyphs are in the same place whatever
// layout types the plain characters.

#ifndef MOZC_APL_CORE_H_
#define MOZC_APL_CORE_H_

#include <cstdint>
#include <string>

#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "apl/settings.h"

namespace mozc {
namespace apl {

// Modifier keys held during a key press. A frontend that can tell the left
// key from the right sets the side bits (kLeftCtrl, ...). The bits without a
// side (kCtrl, kAlt, kMeta) mean "held, side unknown": a Ctrl or Alt whose
// side is unknown never acts as an APL shift key, but still makes a chord a
// shortcut. Meta counts on either side, so kMeta alone is enough.
enum Modifier : uint32_t {
  kShift = 1 << 0,  // Either Shift key.
  kCtrl = 1 << 1,
  kLeftCtrl = 1 << 2,
  kRightCtrl = 1 << 3,
  kAlt = 1 << 4,
  kLeftAlt = 1 << 5,
  kRightAlt = 1 << 6,  // Also AltGr.
  kMeta = 1 << 7,      // The Windows, Command or Super key.
  kLeftMeta = 1 << 8,
  kRightMeta = 1 << 9,
  // The Caps Lock key is held down. Not the lock: whether the lock is on
  // means nothing to the core.
  kCapsLock = 1 << 10,
};

inline constexpr uint32_t kAnyCtrl = kCtrl | kLeftCtrl | kRightCtrl;
inline constexpr uint32_t kAnyAlt = kAlt | kLeftAlt | kRightAlt;
inline constexpr uint32_t kAnyMeta = kMeta | kLeftMeta | kRightMeta;

// A key press, as the frontend saw it. Key releases and presses of the
// modifier keys themselves are not passed to the core.
struct KeyInput {
  // The physical key, as a W3C KeyboardEvent.code name such as "KeyR" (see
  // base/dom_code.h for the conversions from each platform's key codes).
  // Empty if the frontend does not know it; the key is then passed through.
  absl::string_view code;
  // Modifier bits that are held.
  uint32_t modifiers = 0;
  // The text the person's own keyboard layout gives for this key press, if
  // the frontend knows it. Shifting input does not use it; it is for prefix
  // input, which picks the glyph by the character typed after the prefix.
  absl::string_view text;
};

// What the frontend is to do with a key press.
struct Action {
  enum class Kind {
    // Leave the key press to the application, as if there were no IME. The
    // person's own layout, dead keys and shortcuts work as normal.
    kPassThrough,
    // Insert |text| and swallow the key press.
    kCommit,
  };
  Kind kind = Kind::kPassThrough;
  std::string text;

  static Action PassThrough() { return Action(); }
  static Action Commit(absl::string_view text) {
    return Action{Kind::kCommit, std::string(text)};
  }
  bool operator==(const Action& other) const = default;
};

// Returns true if |modifiers| hold one of the APL shift keys that |settings|
// enable, and no other Ctrl, Alt or Meta key that would make the chord an
// application shortcut instead:
// - Left Alt / Right Alt: that side's Alt, with no other Alt, no Ctrl and no
//   Meta.
// - Left Ctrl / Right Ctrl: that side's Ctrl, with no Alt and no Meta.
// - Meta, either side: with no Alt and no Ctrl.
// - Caps Lock (the key held, kCapsLock): with no Alt, no Ctrl and no Meta.
// Windows reports a fake left Ctrl with AltGr; the Windows frontend must drop
// it before calling the core.
bool IsAplShiftHeld(uint32_t modifiers, const Settings& settings);

class Core {
 public:
  Core() : Core(Settings()) {}
  explicit Core(const Settings& settings);

  // Replaces the settings. Call it when the settings file changes.
  void SetSettings(const Settings& settings);
  const Settings& settings() const { return settings_; }

  // Returns true if APL input is on: the settings name a layout the core has.
  bool enabled() const { return layout_ != nullptr; }

  // Decides what |key| does.
  Action HandleKey(const KeyInput& key);

  // Forgets anything in progress. Call it when focus moves or the input
  // method is switched off. (Nothing is kept between key presses yet.)
  void Reset() {}

 private:
  Settings settings_;
  const Layout* layout_ = nullptr;  // nullptr: APL input is off.
};

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_CORE_H_
