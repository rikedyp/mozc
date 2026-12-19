// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/ibus/apl_key_tracker.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "apl/core.h"
#include "base/dom_code.h"
#include "unix/ibus/ibus_header.h"

namespace mozc {
namespace ibus {
namespace {

constexpr uint kMetaStateMask =
    IBUS_MOD4_MASK | IBUS_SUPER_MASK | IBUS_HYPER_MASK | IBUS_META_MASK;
constexpr uint kAltStateMask = IBUS_MOD1_MASK | IBUS_MOD5_MASK;

struct SideModifier {
  uint keycode;  // evdev
  uint32_t side;
  uint state_mask;  // The state bits the key sets while it is held.
};
constexpr SideModifier kSideModifiers[] = {
    {29, apl::kLeftCtrl, IBUS_CONTROL_MASK},   // KEY_LEFTCTRL
    {97, apl::kRightCtrl, IBUS_CONTROL_MASK},  // KEY_RIGHTCTRL
    {56, apl::kLeftAlt, IBUS_MOD1_MASK},       // KEY_LEFTALT
    // Right Alt is Alt (Mod1) or AltGr (Mod5), depending on the layout.
    {100, apl::kRightAlt, kAltStateMask},      // KEY_RIGHTALT
    {125, apl::kLeftMeta, kMetaStateMask},     // KEY_LEFTMETA
    {126, apl::kRightMeta, kMetaStateMask},    // KEY_RIGHTMETA
};

// Caps Lock, by position. The state says whether the lock is on, not whether
// the key is held, so only the key's own press and release are tracked.
constexpr uint kCapsLockKeycode = 58;  // KEY_CAPSLOCK

bool IsModifierKeyval(uint keyval) {
  return (keyval >= IBUS_Shift_L && keyval <= IBUS_Hyper_R) ||
         (keyval >= IBUS_ISO_Lock && keyval <= IBUS_ISO_Last_Group_Lock) ||
         (keyval >= IBUS_ISO_Level5_Shift && keyval <= IBUS_ISO_Level5_Lock);
}

}  // namespace

bool AplKeyTracker::Translate(uint keyval, uint keycode, uint state,
                              apl::KeyInput* input) {
  const bool is_key_up = (state & IBUS_RELEASE_MASK) != 0;

  // Track the modifier keys by position.
  if (keycode == kCapsLockKeycode) {
    if (is_key_up) {
      sides_ &= ~apl::kCapsLock;
    } else {
      sides_ |= apl::kCapsLock;
    }
    return false;
  }
  for (const SideModifier& modifier : kSideModifiers) {
    if (keycode == modifier.keycode) {
      if (is_key_up) {
        sides_ &= ~modifier.side;
      } else {
        sides_ |= modifier.side;
      }
      return false;
    }
  }
  // Drop the ones the state contradicts: a release was missed, e.g. because
  // the focus moved while the key was held.
  for (const SideModifier& modifier : kSideModifiers) {
    if ((state & modifier.state_mask) == 0) {
      sides_ &= ~modifier.side;
    }
  }
  if (is_key_up || IsModifierKeyval(keyval)) {
    return false;
  }

  uint32_t modifiers = sides_;
  if (state & IBUS_SHIFT_MASK) {
    modifiers |= apl::kShift;
  }
  // A modifier the state reports, but whose key was not seen (it was pressed
  // before the focus came here, or another key produces it).
  if ((state & IBUS_CONTROL_MASK) && !(sides_ & apl::kAnyCtrl)) {
    modifiers |= apl::kCtrl;
  }
  if ((state & kAltStateMask) && !(sides_ & apl::kAnyAlt)) {
    modifiers |= apl::kAlt;
  }
  if ((state & kMetaStateMask) && !(sides_ & apl::kAnyMeta)) {
    modifiers |= apl::kMeta;
  }

  std::optional<absl::string_view> code;
  if (keycode <= 0xFFFF) {
    code = dom_code::FromEvdev(static_cast<uint16_t>(keycode));
  }
  *input = apl::KeyInput{.code = code.value_or(""), .modifiers = modifiers};
  return true;
}

}  // namespace ibus
}  // namespace mozc
