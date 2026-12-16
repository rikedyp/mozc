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

  const std::optional<absl::string_view> code =
      dom_code::FromWinScanCode(scan_code);
  *input = apl::KeyInput{.code = code.value_or(""), .modifiers = modifiers};
  return true;
}

}  // namespace aplime
}  // namespace win32
}  // namespace mozc
