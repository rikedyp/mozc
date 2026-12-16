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
