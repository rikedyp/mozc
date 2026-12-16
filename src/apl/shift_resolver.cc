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

#include "apl/shift_resolver.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "apl/core.h"
#include "apl/layout.h"
#include "apl/settings.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace apl {
namespace {

using ::mozc::commands::KeyEvent;

// The core's modifier bits for |key|. Like KeyEventUtil::GetModifiers, the
// |modifiers| bitfield wins over |modifier_keys| when it is set.
uint32_t ToCoreModifiers(const KeyEvent& key) {
  uint32_t bits = 0;
  if (key.has_modifiers()) {
    bits = key.modifiers();
  } else {
    for (const int modifier : key.modifier_keys()) {
      bits |= modifier;
    }
  }
  struct Mapping {
    uint32_t proto;
    uint32_t core;
  };
  constexpr Mapping kMappings[] = {
      {KeyEvent::SHIFT, kShift},          {KeyEvent::LEFT_SHIFT, kShift},
      {KeyEvent::RIGHT_SHIFT, kShift},    {KeyEvent::CTRL, kCtrl},
      {KeyEvent::LEFT_CTRL, kLeftCtrl},   {KeyEvent::RIGHT_CTRL, kRightCtrl},
      {KeyEvent::ALT, kAlt},              {KeyEvent::LEFT_ALT, kLeftAlt},
      {KeyEvent::RIGHT_ALT, kRightAlt},   {KeyEvent::META, kMeta},
      {KeyEvent::LEFT_META, kLeftMeta},   {KeyEvent::RIGHT_META, kRightMeta},
  };
  uint32_t modifiers = 0;
  for (const Mapping& mapping : kMappings) {
    if (bits & mapping.proto) {
      modifiers |= mapping.core;
    }
  }
  // The Windows frontend reports AltGr as LEFT_CTRL + RIGHT_ALT, and Windows
  // treats Ctrl + Right Alt as AltGr anyway: the left Ctrl is not a key the
  // person holds.
  if ((modifiers & kRightAlt) && !(modifiers & kRightCtrl)) {
    modifiers &= ~(kCtrl | kLeftCtrl);
  }
  return modifiers;
}

// The shift keys of |config|, with the proto defaults for unset fields, as
// the server has always read them.
Settings ToShiftSettings(const config::Config::AplConfig& config) {
  Settings settings;
  settings.shift_right_alt = config.shift_altgr();
  settings.shift_left_ctrl = config.shift_left_ctrl();
  settings.shift_right_ctrl = config.shift_right_ctrl();
  settings.shift_meta = config.shift_meta();
  return settings;
}

}  // namespace

bool IsAplShiftHeld(const KeyEvent& key,
                    const config::Config::AplConfig& config) {
  return IsAplShiftHeld(ToCoreModifiers(key), ToShiftSettings(config));
}

std::optional<absl::string_view> ResolveShiftedGlyph(
    const KeyEvent& key, const config::Config::AplConfig& config,
    const Layout& layout) {
  if (!key.has_physical_key() || key.has_special_key()) {
    return std::nullopt;
  }
  const uint32_t modifiers = ToCoreModifiers(key);
  if (!IsAplShiftHeld(modifiers, ToShiftSettings(config))) {
    return std::nullopt;
  }
  const Layout::Level level =
      (modifiers & kShift) ? Layout::Level::kAplShift : Layout::Level::kApl;
  return layout.Lookup(key.physical_key(), level);
}

}  // namespace apl
}  // namespace mozc
