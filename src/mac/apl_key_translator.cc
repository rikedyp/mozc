// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "mac/apl_key_translator.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "apl/core.h"
#include "base/dom_code.h"

namespace mozc {
namespace mac {
namespace {

struct SidedModifier {
  uint16_t left_key_code;   // kVK_Control etc.
  uint16_t right_key_code;  // kVK_RightControl etc.
  uint32_t flag;            // Held, either side.
  uint32_t left_flag;
  uint32_t right_flag;
  uint32_t unknown;  // apl::Modifier bits.
  uint32_t left;
  uint32_t right;
};

constexpr SidedModifier kSidedModifiers[] = {
    {0x3B, 0x3E, kMacFlagControl, kMacFlagLeftControl, kMacFlagRightControl,
     apl::kCtrl, apl::kLeftCtrl, apl::kRightCtrl},
    {0x3A, 0x3D, kMacFlagOption, kMacFlagLeftOption, kMacFlagRightOption,
     apl::kAlt, apl::kLeftAlt, apl::kRightAlt},
    {0x37, 0x36, kMacFlagCommand, kMacFlagLeftCommand, kMacFlagRightCommand,
     apl::kMeta, apl::kLeftMeta, apl::kRightMeta},
};

constexpr uint16_t kVkIsoSection = 0x0A;
constexpr uint16_t kVkAnsiGrave = 0x32;

// Undoes the swap macOS makes on ISO keyboards (see OnKeyDown).
uint16_t UnswapIsoKeyCode(uint16_t mac_key_code) {
  switch (mac_key_code) {
    case kVkIsoSection:
      return kVkAnsiGrave;
    case kVkAnsiGrave:
      return kVkIsoSection;
    default:
      return mac_key_code;
  }
}

}  // namespace

void AplKeyTranslator::OnFlagsChanged(uint16_t mac_key_code, uint32_t flags) {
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

apl::KeyInput AplKeyTranslator::OnKeyDown(uint16_t mac_key_code,
                                          uint32_t flags,
                                          absl::string_view text,
                                          bool iso_keyboard) const {
  uint32_t modifiers = (flags & kMacFlagShift) ? apl::kShift : 0;
  for (const SidedModifier& modifier : kSidedModifiers) {
    if ((flags & modifier.flag) == 0) {
      continue;
    }
    const uint32_t both = modifier.left_flag | modifier.right_flag;
    uint32_t sides = flags & both;
    if (sides == 0) {
      sides = sides_ & both;
    }
    if (sides == 0) {
      modifiers |= modifier.unknown;
    }
    if (sides & modifier.left_flag) {
      modifiers |= modifier.left;
    }
    if (sides & modifier.right_flag) {
      modifiers |= modifier.right;
    }
  }
  const std::optional<absl::string_view> code =
      dom_code::FromMacKeyCode(
          iso_keyboard ? UnswapIsoKeyCode(mac_key_code) : mac_key_code);
  return apl::KeyInput{
      .code = code.value_or(""), .modifiers = modifiers, .text = text};
}

}  // namespace mac
}  // namespace mozc
