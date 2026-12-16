// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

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
