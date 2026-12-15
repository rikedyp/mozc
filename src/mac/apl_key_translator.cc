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


#include "mac/apl_key_translator.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "apl/shift_resolver.h"
#include "base/dom_code.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace mac {
namespace {

using ::mozc::commands::KeyEvent;

struct SidedModifier {
  uint16_t left_key_code;   // kVK_Control etc.
  uint16_t right_key_code;  // kVK_RightControl etc.
  uint32_t flag;
  uint32_t left_flag;
  uint32_t right_flag;
};

constexpr SidedModifier kSidedModifiers[] = {
    {0x3B, 0x3E, kMacFlagControl, kMacFlagLeftControl, kMacFlagRightControl},
    {0x3A, 0x3D, kMacFlagOption, kMacFlagLeftOption, kMacFlagRightOption},
    {0x37, 0x36, kMacFlagCommand, kMacFlagLeftCommand, kMacFlagRightCommand},
};

}  // namespace

void ModifierSideTracker::OnFlagsChanged(uint16_t mac_key_code,
                                         uint32_t flags) {
  for (const SidedModifier& modifier : kSidedModifiers) {
    const uint32_t both = modifier.left_flag | modifier.right_flag;
    if ((flags & modifier.flag) == 0) {
      sides_ &= ~both;
      continue;
    }
    if ((flags & both) != 0) {
      // The event says which side itself.
      sides_ = (sides_ & ~both) | (flags & both);
      continue;
    }
    // The modifier is held and this is one of its keys: the key was pressed,
    // or it was released while the one on the other side is still held.
    if (mac_key_code == modifier.left_key_code) {
      sides_ ^= modifier.left_flag;
    } else if (mac_key_code == modifier.right_key_code) {
      sides_ ^= modifier.right_flag;
    }
  }
}

uint32_t ModifierSideTracker::WithSides(uint32_t flags) const {
  for (const SidedModifier& modifier : kSidedModifiers) {
    const uint32_t both = modifier.left_flag | modifier.right_flag;
    if ((flags & modifier.flag) == 0) {
      flags &= ~both;
    } else if ((flags & both) == 0) {
      const uint32_t tracked = sides_ & both;
      flags |= (tracked != 0) ? tracked : modifier.left_flag;
    }
  }
  return flags;
}

config::Config::AplConfig ToAplConfig(const AplSettings& settings) {
  config::Config::AplConfig config;
  config.set_layout(settings.layout);
  config.set_shift_altgr(settings.shift_right_option);
  config.set_shift_left_ctrl(settings.shift_left_control);
  config.set_shift_right_ctrl(settings.shift_right_control);
  // The core takes Meta on either side; BuildAplKeyEvent only reports the
  // right one.
  config.set_shift_meta(settings.shift_right_command);
  return config;
}

bool BuildAplKeyEvent(uint16_t mac_key_code, uint32_t flags,
                      const AplSettings& settings, KeyEvent* key) {
  const bool control = flags & kMacFlagControl;
  const bool option = flags & kMacFlagOption;
  const bool command = flags & kMacFlagCommand;
  const bool left_control = control && (flags & kMacFlagLeftControl);
  const bool right_control = control && (flags & kMacFlagRightControl);
  const bool left_option = option && (flags & kMacFlagLeftOption);
  const bool right_option = option && (flags & kMacFlagRightOption);
  const bool left_command = command && (flags & kMacFlagLeftCommand);
  const bool right_command = command && (flags & kMacFlagRightCommand);

  // A chord that also holds another of Control, Option and Command is a
  // shortcut and is left alone, as is Right Option with Left Option.
  const bool by_option = settings.shift_right_option && right_option &&
                         !left_option && !control && !command;
  const bool by_control =
      ((settings.shift_left_control && left_control) ||
       (settings.shift_right_control && right_control)) &&
      !option && !command;
  const bool by_command = settings.shift_right_command && right_command &&
                          !left_command && !control && !option;
  if (!by_option && !by_control && !by_command) {
    return false;
  }

  const std::optional<absl::string_view> code =
      dom_code::FromMacKeyCode(mac_key_code);
  if (!code.has_value()) {
    return false;
  }

  key->Clear();
  key->set_physical_key(*code);
  if (flags & kMacFlagShift) {
    key->add_modifier_keys(KeyEvent::SHIFT);
  }
  if (by_option) {
    key->add_modifier_keys(KeyEvent::ALT);
    key->add_modifier_keys(KeyEvent::RIGHT_ALT);
  } else if (by_control) {
    key->add_modifier_keys(KeyEvent::CTRL);
    if (left_control) {
      key->add_modifier_keys(KeyEvent::LEFT_CTRL);
    }
    if (right_control) {
      key->add_modifier_keys(KeyEvent::RIGHT_CTRL);
    }
  } else {
    key->add_modifier_keys(KeyEvent::META);
    key->add_modifier_keys(KeyEvent::RIGHT_META);
  }
  return true;
}

std::optional<absl::string_view> AplGlyphForKey(uint16_t mac_key_code,
                                                uint32_t flags,
                                                const AplSettings& settings) {
  if (settings.layout.empty()) {
    return std::nullopt;
  }
  const apl::Layout* layout = apl::Layout::Get(settings.layout);
  if (layout == nullptr) {
    return std::nullopt;
  }
  KeyEvent key;
  if (!BuildAplKeyEvent(mac_key_code, flags, settings, &key)) {
    return std::nullopt;
  }
  return apl::ResolveShiftedGlyph(key, ToAplConfig(settings), *layout);
}

}  // namespace mac
}  // namespace mozc
