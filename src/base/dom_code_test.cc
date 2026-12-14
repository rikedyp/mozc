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

#include "base/dom_code.h"

#include <cstdint>
#include <optional>
#include <set>

#include "absl/strings/string_view.h"
#include "testing/gunit.h"

namespace mozc {
namespace dom_code {
namespace {

// The raw table, expanded independently of dom_code.cc so that every row can
// be checked.
struct Row {
  uint16_t evdev;
  uint16_t xkb;
  uint16_t win;
  uint16_t mac;
  const char* code;
};

#define DOM_CODE_DECLARATION constexpr Row kRows[] =
#define DOM_CODE(usb, evdev, xkb, win, mac, code, id) \
  {evdev, xkb, win, mac, code}
#include "base/dom_code_data.inc"
#undef DOM_CODE
#undef DOM_CODE_DECLARATION

constexpr uint16_t kNoEvdev = 0x0000;
constexpr uint16_t kNoXkb = 0x0000;
constexpr uint16_t kNoWin = 0x0000;
constexpr uint16_t kNoMac = 0xffff;

TEST(DomCodeTest, NoDuplicateNativeCodes) {
  std::set<uint16_t> evdev, xkb, win, mac;
  for (const Row& row : kRows) {
    if (row.evdev != kNoEvdev) {
      EXPECT_TRUE(evdev.insert(row.evdev).second) << "evdev " << row.evdev;
    }
    if (row.xkb != kNoXkb) {
      EXPECT_TRUE(xkb.insert(row.xkb).second) << "xkb " << row.xkb;
    }
    if (row.win != kNoWin) {
      EXPECT_TRUE(win.insert(row.win).second) << "win " << row.win;
    }
    if (row.mac != kNoMac) {
      EXPECT_TRUE(mac.insert(row.mac).second) << "mac " << row.mac;
    }
  }
}

TEST(DomCodeTest, EveryRowRoundTrips) {
  for (const Row& row : kRows) {
    if (row.code == nullptr) {
      continue;
    }
    const absl::string_view code = row.code;
    EXPECT_TRUE(IsValidCode(code)) << code;
    if (row.evdev != kNoEvdev) {
      EXPECT_EQ(FromEvdev(row.evdev), code);
    }
    if (row.xkb != kNoXkb) {
      EXPECT_EQ(FromXkb(row.xkb), code);
    }
    if (row.win != kNoWin) {
      EXPECT_EQ(FromWinScanCode(row.win), code);
    }
    if (row.mac != kNoMac) {
      EXPECT_EQ(FromMacKeyCode(row.mac), code);
    }
  }
}

TEST(DomCodeTest, RowsWithoutCodeNeverMatch) {
  for (const Row& row : kRows) {
    if (row.code != nullptr) {
      continue;
    }
    if (row.evdev != kNoEvdev) {
      EXPECT_EQ(FromEvdev(row.evdev), std::nullopt) << "evdev " << row.evdev;
    }
    if (row.xkb != kNoXkb) {
      EXPECT_EQ(FromXkb(row.xkb), std::nullopt) << "xkb " << row.xkb;
    }
    if (row.win != kNoWin) {
      EXPECT_EQ(FromWinScanCode(row.win), std::nullopt) << "win " << row.win;
    }
    if (row.mac != kNoMac) {
      EXPECT_EQ(FromMacKeyCode(row.mac), std::nullopt) << "mac " << row.mac;
    }
  }
}

TEST(DomCodeTest, SpotChecks) {
  struct {
    absl::string_view code;
    uint16_t win;
    uint16_t evdev;
    uint16_t xkb;
    uint16_t mac;
  } constexpr kTestCases[] = {
      {"KeyA", 0x1E, 30, 38, 0x00},
      {"Backquote", 0x29, 41, 49, 0x32},
      {"IntlBackslash", 0x56, 86, 94, 0x0A},
      {"Backslash", 0x2B, 43, 51, 0x2A},
      {"ArrowLeft", 0xE04B, 105, 113, 0x7B},
  };
  for (const auto& test_case : kTestCases) {
    EXPECT_EQ(FromWinScanCode(test_case.win), test_case.code);
    EXPECT_EQ(FromEvdev(test_case.evdev), test_case.code);
    EXPECT_EQ(FromXkb(test_case.xkb), test_case.code);
    EXPECT_EQ(FromMacKeyCode(test_case.mac), test_case.code);
  }
}

TEST(DomCodeTest, WinExtendedKeys) {
  EXPECT_EQ(FromWinScanCode(0x004B), "Numpad4");
  EXPECT_EQ(FromWinScanCode(0xE04B), "ArrowLeft");
  EXPECT_EQ(FromWinScanCode(0x001C), "Enter");
  EXPECT_EQ(FromWinScanCode(0xE01C), "NumpadEnter");
  EXPECT_EQ(FromWinScanCode(0x001D), "ControlLeft");
  EXPECT_EQ(FromWinScanCode(0xE01D), "ControlRight");
  EXPECT_EQ(FromWinScanCode(0x0038), "AltLeft");
  EXPECT_EQ(FromWinScanCode(0xE038), "AltRight");
  EXPECT_EQ(FromWinScanCode(0x0045), "Pause");
  EXPECT_EQ(FromWinScanCode(0xE045), "NumLock");
}

TEST(DomCodeTest, NoneAndUnknownValues) {
  // "None" values.
  EXPECT_EQ(FromWinScanCode(0x0000), std::nullopt);
  EXPECT_EQ(FromEvdev(0), std::nullopt);
  EXPECT_EQ(FromXkb(0), std::nullopt);
  EXPECT_EQ(FromMacKeyCode(0xFFFF), std::nullopt);
  // Mac 0x0000 is a real key.
  EXPECT_EQ(FromMacKeyCode(0x0000), "KeyA");
  // Values that are not in the table.
  EXPECT_EQ(FromWinScanCode(0x007F), std::nullopt);
  EXPECT_EQ(FromWinScanCode(0xE000), std::nullopt);
  EXPECT_EQ(FromEvdev(0xFFFF), std::nullopt);
  EXPECT_EQ(FromXkb(0xFFFF), std::nullopt);
  EXPECT_EQ(FromMacKeyCode(0xFFFE), std::nullopt);
}

TEST(DomCodeTest, IsValidCode) {
  EXPECT_TRUE(IsValidCode("KeyA"));
  EXPECT_TRUE(IsValidCode("IntlBackslash"));
  EXPECT_FALSE(IsValidCode("Unidentified"));
  EXPECT_FALSE(IsValidCode("keya"));
  EXPECT_FALSE(IsValidCode(""));
}

}  // namespace
}  // namespace dom_code
}  // namespace mozc
