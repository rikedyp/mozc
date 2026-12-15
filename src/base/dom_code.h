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

// Maps native keyboard codes to W3C UI Events KeyboardEvent.code values
// (https://www.w3.org/TR/uievents-code/), e.g. "KeyA", "IntlBackslash".
//
// The values identify the physical key, independent of the active keyboard
// layout and of modifiers. They are what clients put in
// commands::KeyEvent::physical_key.
//
// The data comes from Chromium's dom_code_data.inc (see dom_code.cc). Each
// lookup returns std::nullopt when the native code is not in the table, is the
// column's "none" value, or maps to a key without a standard code string.
//
// Platform quirks (e.g. the fake LCtrl Windows sends before AltGr, the macOS
// ISO key swap, VK_PACKET) are deliberately not handled here; they belong to
// the frontends.

#ifndef MOZC_BASE_DOM_CODE_H_
#define MOZC_BASE_DOM_CODE_H_

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"

namespace mozc {
namespace dom_code {

// Windows scan code (LPARAM bits 16-23), with 0xE0 in the high byte when the
// extended-key flag (LPARAM bit 24) is set, e.g. 0x001E for "KeyA" and 0xE04B
// for "ArrowLeft". 0x0000 never matches.
std::optional<absl::string_view> FromWinScanCode(uint16_t scan_code);

// Linux evdev code (KEY_* in <linux/input-event-codes.h>), as used by IBus.
// 0 never matches.
std::optional<absl::string_view> FromEvdev(uint16_t evdev_code);

// XKB keycode (evdev + 8), as used by fcitx5. 0 never matches.
std::optional<absl::string_view> FromXkb(uint16_t xkb_code);

// macOS virtual key code (kVK_* in <HIToolbox/Events.h>). 0x0000 is "KeyA";
// 0xFFFF never matches.
std::optional<absl::string_view> FromMacKeyCode(uint16_t mac_key_code);

// Returns true if |code| is a KeyboardEvent.code value in the table. The
// comparison is case-sensitive, and "Unidentified" is not valid.
bool IsValidCode(absl::string_view code);

}  // namespace dom_code
}  // namespace mozc

#endif  // MOZC_BASE_DOM_CODE_H_
