// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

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
