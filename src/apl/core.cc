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

#include "apl/core.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "apl/settings.h"

namespace mozc {
namespace apl {

namespace {

// Drops the "side unknown" bit of a family whose side is known, so that
// kAlt | kRightAlt means the same as kRightAlt.
uint32_t Normalize(uint32_t modifiers) {
  if (modifiers & (kLeftCtrl | kRightCtrl)) modifiers &= ~kCtrl;
  if (modifiers & (kLeftAlt | kRightAlt)) modifiers &= ~kAlt;
  if (modifiers & (kLeftMeta | kRightMeta)) modifiers &= ~kMeta;
  return modifiers;
}

}  // namespace

bool IsAplShiftHeld(uint32_t modifiers, const Settings& settings) {
  modifiers = Normalize(modifiers);
  const bool ctrl = modifiers & kAnyCtrl;
  const bool alt = modifiers & kAnyAlt;
  const bool meta = modifiers & kAnyMeta;
  if (alt) {
    // Right Alt alone. Left Alt, and Alt with Ctrl or Meta, are shortcuts.
    return settings.shift_right_alt && (modifiers & kRightAlt) &&
           !(modifiers & (kAlt | kLeftAlt)) && !ctrl && !meta;
  }
  if (ctrl) {
    return !meta && ((settings.shift_left_ctrl && (modifiers & kLeftCtrl)) ||
                     (settings.shift_right_ctrl && (modifiers & kRightCtrl)));
  }
  return settings.shift_meta && meta;
}

Core::Core(const Settings& settings) { SetSettings(settings); }

void Core::SetSettings(const Settings& settings) {
  settings_ = settings;
  layout_ = settings_.layout.empty() ? nullptr : Layout::Get(settings_.layout);
}

Action Core::HandleKey(const KeyInput& key) {
  if (layout_ == nullptr || key.code.empty() ||
      !IsAplShiftHeld(key.modifiers, settings_)) {
    return Action::PassThrough();
  }
  const Layout::Level level =
      (key.modifiers & kShift) ? Layout::Level::kAplShift : Layout::Level::kApl;
  const std::optional<absl::string_view> glyph =
      layout_->Lookup(key.code, level);
  if (!glyph.has_value()) {
    return Action::PassThrough();
  }
  return Action::Commit(*glyph);
}

}  // namespace apl
}  // namespace mozc
