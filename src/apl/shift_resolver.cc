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
#include "apl/layout.h"
#include "composer/key_event_util.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace apl {

using ::mozc::commands::KeyEvent;

bool IsAplShiftHeld(const KeyEvent& key,
                    const config::Config::AplConfig& config) {
  const uint32_t modifiers = KeyEventUtil::GetModifiers(key);
  const bool left_alt = modifiers & KeyEvent::LEFT_ALT;
  const bool right_alt = modifiers & KeyEvent::RIGHT_ALT;
  const bool left_ctrl = modifiers & KeyEvent::LEFT_CTRL;
  const bool right_ctrl = modifiers & KeyEvent::RIGHT_CTRL;

  if (config.shift_altgr() && right_alt && !left_alt) {
    return true;
  }
  if (KeyEventUtil::HasAlt(modifiers)) {
    // Ctrl+Alt that is not AltGr, or AltGr when AltGr is not an APL shift
    // key: leave it to the application.
    return false;
  }
  if ((config.shift_left_ctrl() && left_ctrl) ||
      (config.shift_right_ctrl() && right_ctrl)) {
    return true;
  }
  // Meta on its own. With Ctrl it is left to the desktop or the application.
  return config.shift_meta() && KeyEventUtil::HasMeta(modifiers) &&
         !KeyEventUtil::HasCtrl(modifiers);
}

std::optional<absl::string_view> ResolveShiftedGlyph(
    const KeyEvent& key, const config::Config::AplConfig& config,
    const Layout& layout) {
  if (!key.has_physical_key() || key.has_special_key()) {
    return std::nullopt;
  }
  if (!IsAplShiftHeld(key, config)) {
    return std::nullopt;
  }
  const Layout::Level level =
      KeyEventUtil::HasShift(KeyEventUtil::GetModifiers(key))
          ? Layout::Level::kAplShift
          : Layout::Level::kApl;
  return layout.Lookup(key.physical_key(), level);
}

}  // namespace apl
}  // namespace mozc
