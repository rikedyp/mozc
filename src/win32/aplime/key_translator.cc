// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


#include "win32/aplime/key_translator.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"
#include "apl/core.h"
#include "base/dom_code.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

// Virtual-key codes (winuser.h), which are fixed.
constexpr uint32_t kVkShift = 0x10;
constexpr uint32_t kVkControl = 0x11;
constexpr uint32_t kVkMenu = 0x12;
constexpr uint32_t kVkCapital = 0x14;
constexpr uint32_t kVkLeftWin = 0x5B;
constexpr uint32_t kVkRightWin = 0x5C;
constexpr uint32_t kVkLeftShift = 0xA0;
constexpr uint32_t kVkRightMenu = 0xA5;
constexpr uint32_t kVkProcessKey = 0xE5;
constexpr uint32_t kVkPacket = 0xE7;

bool IsModifierOrVirtual(uint32_t virtual_key) {
  switch (virtual_key) {
    case kVkShift:
    case kVkControl:
    case kVkMenu:
    case kVkCapital:
    case kVkLeftWin:
    case kVkRightWin:
    case kVkProcessKey:
    case kVkPacket:
      return true;
    default:
      // VK_LSHIFT .. VK_RMENU.
      return virtual_key >= kVkLeftShift && virtual_key <= kVkRightMenu;
  }
}

}  // namespace

uint16_t ScanCodeFromLParam(uint32_t lparam) {
  const uint16_t scan_code = (lparam >> 16) & 0xFF;
  const bool extended = (lparam >> 24) & 1;
  return extended ? (0xE000 | scan_code) : scan_code;
}

bool TranslateKey(uint32_t virtual_key, uint16_t scan_code,
                  const ModifierKeys& keys, bool layout_has_altgr,
                  apl::KeyInput* input) {
  if (IsModifierOrVirtual(virtual_key)) {
    return false;
  }
  uint32_t modifiers = 0;
  if (keys.left_shift || keys.right_shift) modifiers |= apl::kShift;
  // The fake Left Ctrl of AltGr.
  if (keys.left_ctrl && !(layout_has_altgr && keys.right_alt)) {
    modifiers |= apl::kLeftCtrl;
  }
  if (keys.right_ctrl) modifiers |= apl::kRightCtrl;
  if (keys.left_alt) modifiers |= apl::kLeftAlt;
  if (keys.right_alt) modifiers |= apl::kRightAlt;
  if (keys.left_win) modifiers |= apl::kLeftMeta;
  if (keys.right_win) modifiers |= apl::kRightMeta;
  if (keys.caps_lock) modifiers |= apl::kCapsLock;

  const std::optional<absl::string_view> code =
      dom_code::FromWinScanCode(scan_code);
  *input = apl::KeyInput{.code = code.value_or(""), .modifiers = modifiers};
  return true;
}

}  // namespace aplime
}  // namespace win32
}  // namespace mozc
