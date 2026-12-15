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


// Turns a macOS key event into what the APL core (//apl) needs. Plain C++ so
// that it can be tested without AppKit.

#ifndef MOZC_MAC_APL_KEY_TRANSLATOR_H_
#define MOZC_MAC_APL_KEY_TRANSLATOR_H_

#include <cstdint>
#include <optional>
#include <string>

#include "absl/strings/string_view.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace mac {

// Bits of NSEvent.modifierFlags. The device-independent ones are
// NSEventModifierFlag*; the device-dependent ones, which say which side a
// modifier key is on, are NX_DEVICE*KEYMASK from
// <IOKit/hidsystem/IOLLEvent.h>.
inline constexpr uint32_t kMacFlagCapsLock = 1u << 16;
inline constexpr uint32_t kMacFlagShift = 1u << 17;
inline constexpr uint32_t kMacFlagControl = 1u << 18;
inline constexpr uint32_t kMacFlagOption = 1u << 19;
inline constexpr uint32_t kMacFlagCommand = 1u << 20;
inline constexpr uint32_t kMacFlagLeftControl = 0x00000001;
inline constexpr uint32_t kMacFlagLeftShift = 0x00000002;
inline constexpr uint32_t kMacFlagRightShift = 0x00000004;
inline constexpr uint32_t kMacFlagLeftCommand = 0x00000008;
inline constexpr uint32_t kMacFlagRightCommand = 0x00000010;
inline constexpr uint32_t kMacFlagLeftOption = 0x00000020;
inline constexpr uint32_t kMacFlagRightOption = 0x00000040;
inline constexpr uint32_t kMacFlagRightControl = 0x00002000;

// Per-user settings of the macOS frontend.
struct AplSettings {
  // Locale of the layout ("en-GB", "en-US"). Empty, or a locale without a
  // layout, turns APL input off.
  std::string layout = "en-GB";
  // Which keys act as the APL shift key.
  bool shift_right_option = true;
  bool shift_right_control = true;
  bool shift_left_control = false;
  bool shift_right_command = false;
};

// Remembers which side of Control, Option and Command is held, from the
// flags-changed events of the modifier keys. Key-down events are expected to
// carry the device-dependent bits themselves; this is the fallback for when
// they do not.
class ModifierSideTracker {
 public:
  // Call for every NSEventTypeFlagsChanged event.
  void OnFlagsChanged(uint16_t mac_key_code, uint32_t flags);

  // Returns |flags| with the device-dependent bits of Control, Option and
  // Command filled in. For each of them: if the modifier is not held its side
  // bits are cleared; if |flags| already says which side, that is kept;
  // otherwise the tracked side is used, and if none is known, the left one.
  uint32_t WithSides(uint32_t flags) const;

  void Clear() { sides_ = 0; }

 private:
  uint32_t sides_ = 0;  // kMacFlag{Left,Right}{Control,Option,Command} bits.
};

// The Config.apl_config equivalent of |settings|.
config::Config::AplConfig ToAplConfig(const AplSettings& settings);

// Fills |key| for a key-down of |mac_key_code| (a kVK_* virtual key code) with
// |flags| held, and returns true, if the chord is one to offer to the APL
// core: an enabled APL shift key is held, no other of Control, Option and
// Command is (that would make it a shortcut), and the key has a W3C code.
// |flags| must carry the device-dependent bits (see ModifierSideTracker).
bool BuildAplKeyEvent(uint16_t mac_key_code, uint32_t flags,
                      const AplSettings& settings, commands::KeyEvent* key);

// The glyph to insert for the key-down, or std::nullopt if the key event is
// to be left to the application.
std::optional<absl::string_view> AplGlyphForKey(uint16_t mac_key_code,
                                                uint32_t flags,
                                                const AplSettings& settings);

}  // namespace mac
}  // namespace mozc

#endif  // MOZC_MAC_APL_KEY_TRANSLATOR_H_
