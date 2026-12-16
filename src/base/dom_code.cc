// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "base/dom_code.h"

#include <cstdint>
#include <optional>

#include "absl/strings/string_view.h"

namespace mozc {
namespace dom_code {
namespace {

// One row of the table. The USB HID usage and Chromium's enum identifier are
// not needed and are dropped.
struct Entry {
  uint16_t evdev;
  uint16_t xkb;
  uint16_t win;
  uint16_t mac;
  const char* code;  // nullptr for keys without a standard code string.
};

// dom_code_data.inc is a verbatim copy of Chromium's
//   ui/events/keycodes/dom/dom_code_data.inc
// at commit 863ae6f44a6d93d0aaa3674b0554f4a9298d5fd1
//   https://chromium.googlesource.com/chromium/src/+/863ae6f44a6d93d0aaa3674b0554f4a9298d5fd1/ui/events/keycodes/dom/dom_code_data.inc
// Copyright The Chromium Authors, BSD-3-Clause (see
// data/installer/credits_en.html). Do not edit it; to update, copy the file
// from a newer Chromium commit and update the commit above.
#define DOM_CODE_DECLARATION constexpr Entry kTable[] =
#define DOM_CODE(usb, evdev, xkb, win, mac, code, id) \
  {evdev, xkb, win, mac, code}
#include "base/dom_code_data.inc"
#undef DOM_CODE
#undef DOM_CODE_DECLARATION

// "No native code" value of each column.
constexpr uint16_t kNoEvdev = 0x0000;
constexpr uint16_t kNoXkb = 0x0000;
constexpr uint16_t kNoWin = 0x0000;
constexpr uint16_t kNoMac = 0xffff;  // 0x0000 is kVK_ANSI_A.

std::optional<absl::string_view> Find(uint16_t Entry::*column,
                                      uint16_t none_value, uint16_t value) {
  if (value == none_value) {
    return std::nullopt;
  }
  for (const Entry& entry : kTable) {
    // Rows without a code string never match.
    if (entry.code != nullptr && entry.*column == value) {
      return absl::string_view(entry.code);
    }
  }
  return std::nullopt;
}

}  // namespace

std::optional<absl::string_view> FromWinScanCode(uint16_t scan_code) {
  return Find(&Entry::win, kNoWin, scan_code);
}

std::optional<absl::string_view> FromEvdev(uint16_t evdev_code) {
  return Find(&Entry::evdev, kNoEvdev, evdev_code);
}

std::optional<absl::string_view> FromXkb(uint16_t xkb_code) {
  return Find(&Entry::xkb, kNoXkb, xkb_code);
}

std::optional<absl::string_view> FromMacKeyCode(uint16_t mac_key_code) {
  return Find(&Entry::mac, kNoMac, mac_key_code);
}

bool IsValidCode(absl::string_view code) {
  for (const Entry& entry : kTable) {
    if (entry.code != nullptr && code == entry.code) {
      return true;
    }
  }
  return false;
}

}  // namespace dom_code
}  // namespace mozc
