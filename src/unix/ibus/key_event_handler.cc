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

#include "unix/ibus/key_event_handler.h"

#include <cstddef>
#include <cstdint>
#include <optional>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/strings/string_view.h"
#include "base/dom_code.h"

namespace mozc {
namespace ibus {

namespace {
bool IsModifierToBeSentOnKeyUp(const commands::KeyEvent& key_event) {
  if (key_event.modifier_keys_size() == 0) {
    return false;
  }

  if (key_event.modifier_keys_size() == 1 &&
      key_event.modifier_keys(0) == commands::KeyEvent::CAPS) {
    return false;
  }

  return true;
}

// Modifiers that make a key event a desktop shortcut. Such events are never
// sent to the server. Super (Mod4) + Space is IBus's default for switching
// input methods.
constexpr uint kExtraModMask =
    IBUS_MOD4_MASK | IBUS_SUPER_MASK | IBUS_HYPER_MASK | IBUS_META_MASK;

// The side-specific modifier keys, by physical position. IBus keycodes are
// evdev codes (KEY_* in <linux/input-event-codes.h>). |state_mask| is the IBus
// modifier state that every key event carries while the key is held; if none
// of it is set, the key is not acting as that modifier (we missed its release,
// or the layout uses it for something else, e.g. Compose or a level shift).
struct SideModifier {
  uint keycode;
  commands::KeyEvent::ModifierKey side;
  uint state_mask;
};
constexpr uint kMetaStateMask = IBUS_MOD4_MASK | IBUS_SUPER_MASK;
constexpr SideModifier kSideModifiers[] = {
    {29, commands::KeyEvent::LEFT_CTRL, IBUS_CONTROL_MASK},   // KEY_LEFTCTRL
    {97, commands::KeyEvent::RIGHT_CTRL, IBUS_CONTROL_MASK},  // KEY_RIGHTCTRL
    {56, commands::KeyEvent::LEFT_ALT, IBUS_MOD1_MASK},       // KEY_LEFTALT
    // Right Alt is Alt (Mod1) or AltGr (Mod5), depending on the layout.
    {100, commands::KeyEvent::RIGHT_ALT,
     IBUS_MOD1_MASK | IBUS_MOD5_MASK},                        // KEY_RIGHTALT
    {125, commands::KeyEvent::LEFT_META, kMetaStateMask},     // KEY_LEFTMETA
    {126, commands::KeyEvent::RIGHT_META, kMetaStateMask},    // KEY_RIGHTMETA
};

// Returns true if |keyval| is a modifier or lock key: Shift_L ... Hyper_R
// (0xffe1 - 0xffee) or ISO_Lock ... ISO_Last_Group_Lock (0xfe01 - 0xfe0f),
// ISO_Level5_Shift ... ISO_Level5_Lock (0xfe11 - 0xfe13).
bool IsModifierKeyval(uint keyval) {
  return (keyval >= IBUS_Shift_L && keyval <= IBUS_Hyper_R) ||
         (keyval >= IBUS_ISO_Lock && keyval <= IBUS_ISO_Last_Group_Lock) ||
         (keyval >= IBUS_ISO_Level5_Shift && keyval <= IBUS_ISO_Level5_Lock);
}
}  // namespace

KeyEventHandler::KeyEventHandler() : key_translator_(new KeyTranslator) {
  Clear();
}

bool KeyEventHandler::GetKeyEvent(uint keyval, uint keycode, uint modifiers,
                                  config::Config::PreeditMethod preedit_method,
                                  bool layout_is_jp, commands::KeyEvent* key) {
  DCHECK(key);
  key->Clear();

  // Ignore key events with modifiers, except for the below;
  // - Alt (Mod1) - Mozc uses Alt for shortcuts
  // - NumLock (Mod2) - NumLock shouldn't impact shortcuts
  // - Level 5 Shift (Mod3) / Level 3 Shift (Mod5, AltGr) - used for typing
  //   characters/symbols (e.g. Bone/Neo2 layouts, European layouts).
  // This is needed for handling shortcuts such as Super (Mod4) + Space,
  // IBus's default for switching input methods.
  // https://github.com/google/mozc/issues/853
  // https://github.com/google/mozc/issues/1590
  if (modifiers & kExtraModMask) {
    return false;
  }

  if (!key_translator_->Translate(keyval, keycode, modifiers, preedit_method,
                                  layout_is_jp, key)) {
    LOG(ERROR) << "Translate failed";
    return false;
  }

  const bool is_key_up = ((modifiers & IBUS_RELEASE_MASK) != 0);
  return ProcessModifiers(is_key_up, keyval, key);
}

bool KeyEventHandler::GetAplShiftKeyEvent(uint keyval, uint keycode,
                                          uint modifiers,
                                          commands::KeyEvent* key) {
  using commands::KeyEvent;
  DCHECK(key);
  const bool is_key_up = ((modifiers & IBUS_RELEASE_MASK) != 0);

  // Track the side-specific modifier keys.
  for (const SideModifier& modifier : kSideModifiers) {
    if (keycode == modifier.keycode) {
      if (is_key_up) {
        pressed_side_modifiers_ &= ~modifier.side;
      } else {
        pressed_side_modifiers_ |= modifier.side;
      }
      return false;
    }
  }
  // Drop the ones the modifier state contradicts.
  for (const SideModifier& modifier : kSideModifiers) {
    if ((modifiers & modifier.state_mask) == 0) {
      pressed_side_modifiers_ &= ~modifier.side;
    }
  }
  const uint32_t sides = pressed_side_modifiers_;
  if (sides == 0 || is_key_up || IsModifierKeyval(keyval)) {
    return false;
  }

  // Decide whether an enabled APL shift key is held, and nothing that would
  // make the chord a shortcut instead. Left Alt always makes it a shortcut.
  const bool has_ctrl = (modifiers & IBUS_CONTROL_MASK) != 0;
  const bool has_alt = (modifiers & (IBUS_MOD1_MASK | IBUS_MOD5_MASK)) != 0;
  const bool has_meta = (modifiers & kExtraModMask) != 0;
  const bool altgr = apl_shift_keys_.altgr && (sides & KeyEvent::RIGHT_ALT) &&
                     !(sides & KeyEvent::LEFT_ALT) && !has_ctrl && !has_meta;
  const bool ctrl =
      ((apl_shift_keys_.left_ctrl && (sides & KeyEvent::LEFT_CTRL)) ||
       (apl_shift_keys_.right_ctrl && (sides & KeyEvent::RIGHT_CTRL))) &&
      !has_alt && !has_meta;
  const bool meta =
      apl_shift_keys_.meta &&
      (sides & (KeyEvent::LEFT_META | KeyEvent::RIGHT_META)) && !has_ctrl &&
      !has_alt;
  if (!altgr && !ctrl && !meta) {
    return false;
  }

  if (keycode > 0xFFFF) {
    return false;
  }
  const std::optional<absl::string_view> code =
      dom_code::FromEvdev(static_cast<uint16_t>(keycode));
  if (!code.has_value()) {
    return false;
  }

  key->Clear();
  key->set_physical_key(*code);
  if (modifiers & IBUS_SHIFT_MASK) {
    key->add_modifier_keys(KeyEvent::SHIFT);
  }
  if (sides & (KeyEvent::LEFT_CTRL | KeyEvent::RIGHT_CTRL)) {
    key->add_modifier_keys(KeyEvent::CTRL);
  }
  if (sides & (KeyEvent::LEFT_ALT | KeyEvent::RIGHT_ALT)) {
    key->add_modifier_keys(KeyEvent::ALT);
  }
  if (sides & (KeyEvent::LEFT_META | KeyEvent::RIGHT_META)) {
    key->add_modifier_keys(KeyEvent::META);
  }
  for (const SideModifier& modifier : kSideModifiers) {
    if (sides & modifier.side) {
      key->add_modifier_keys(modifier.side);
    }
  }

  // A key other than a modifier has now been pressed, so the modifiers that
  // are held must not be sent as a modifier-only event when they are released
  // (see ProcessModifiers).
  if (!currently_pressed_modifiers_.empty()) {
    is_non_modifier_key_pressed_ = true;
  }
  modifiers_to_be_sent_.clear();
  return true;
}

void KeyEventHandler::ClearAplShift() { pressed_side_modifiers_ = 0; }

void KeyEventHandler::Clear() {
  is_non_modifier_key_pressed_ = false;
  currently_pressed_modifiers_.clear();
  modifiers_to_be_sent_.clear();
}

bool KeyEventHandler::ProcessModifiers(bool is_key_up, uint keyval,
                                       commands::KeyEvent* key_event) {
  // Manage modifier key event.
  // Modifier key event is sent on key up if non-modifier key has not been
  // pressed since key down of modifier keys and no modifier keys are pressed
  // anymore.
  // Following examples are expected behaviors.
  //
  // E.g.) Shift key is special. If Shift + printable key is pressed, key event
  //       does NOT have shift modifiers. It is handled by KeyTranslator class.
  //    <Event from ibus> <Event to server>
  //     Shift down      | None
  //     "a" down        | A
  //     "a" up          | None
  //     Shift up        | None
  //
  // E.g.) Usual key is sent on key down.  Modifier keys are not sent if usual
  //       key is sent.
  //    <Event from ibus> <Event to server>
  //     Ctrl down       | None
  //     "a" down        | Ctrl+a
  //     "a" up          | None
  //     Ctrl up         | None
  //
  // E.g.) Modifier key is sent on key up.
  //    <Event from ibus> <Event to server>
  //     Shift down      | None
  //     Shift up        | Shift
  //
  // E.g.) Multiple modifier keys are sent on the last key up.
  //    <Event from ibus> <Event to server>
  //     Shift down      | None
  //     Control down    | None
  //     Shift up        | None
  //     Control up      | Control+Shift
  //
  // Essentialy we cannot handle modifier key evnet perfectly because
  // - We cannot get current keyboard status with ibus. If some modifiers
  //   are pressed or released without focusing the target window, we
  //   cannot handle it.
  // E.g.)
  //    <Event from ibus> <Event to server>
  //     Ctrl down       | None
  //     (focuses out, Ctrl up, focuses in)
  //     Shift down      | None
  //     Shift up        | None (But we should send Shift key)
  // To avoid a inconsistent state as much as possible, we clear states
  // when key event without modifier keys is sent.

  const bool is_modifier_only =
      !(key_event->has_key_code() || key_event->has_special_key());

  // We may get only up/down key event when a user moves a focus.
  // This code handles such situation as much as possible.
  // This code has a bug. If we send Shift + 'a', KeyTranslator removes a shift
  // modifier and converts 'a' to 'A'. This codes does NOT consider these
  // situation since we don't have enough data to handle it.
  // TODO(hsumita): Moves the logic about a handling of Shift or Caps keys from
  // KeyTranslator to MozcEngine.
  if (key_event->modifier_keys_size() == 0) {
    Clear();
  }

  if (!currently_pressed_modifiers_.empty() && !is_modifier_only) {
    is_non_modifier_key_pressed_ = true;
  }
  if (is_non_modifier_key_pressed_) {
    modifiers_to_be_sent_.clear();
  }

  if (is_key_up) {
    currently_pressed_modifiers_.erase(keyval);
    if (!is_modifier_only) {
      return false;
    }
    if (!currently_pressed_modifiers_.empty() ||
        modifiers_to_be_sent_.empty()) {
      is_non_modifier_key_pressed_ = false;
      return false;
    }
    if (is_non_modifier_key_pressed_) {
      return false;
    }
    DCHECK(!is_non_modifier_key_pressed_);

    // Modifier key event fires
    key_event->mutable_modifier_keys()->Clear();
    for (std::set<commands::KeyEvent::ModifierKey>::const_iterator it =
             modifiers_to_be_sent_.begin();
         it != modifiers_to_be_sent_.end(); ++it) {
      key_event->add_modifier_keys(*it);
    }
    modifiers_to_be_sent_.clear();
  } else if (is_modifier_only) {
    // TODO(hsumita): Supports a key sequence below.
    // - Ctrl down
    // - a down
    // - Alt down
    // We should add Alt key to |currently_pressed_modifiers|, but current
    // implementation does NOT do it.
    if (currently_pressed_modifiers_.empty() ||
        !modifiers_to_be_sent_.empty()) {
      for (size_t i = 0; i < key_event->modifier_keys_size(); ++i) {
        modifiers_to_be_sent_.insert(key_event->modifier_keys(i));
      }
    }
    currently_pressed_modifiers_.insert(keyval);
    return false;
  }

  // Clear modifier data just in case if |key| has no modifier keys.
  if (!IsModifierToBeSentOnKeyUp(*key_event)) {
    Clear();
  }

  return true;
}

}  // namespace ibus
}  // namespace mozc
