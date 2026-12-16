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

// Turns macOS key events into the APL core's KeyInput. Plain C++, so that it
// can be tested without AppKit.
//
// NSEvent.modifierFlags says which of Control, Option and Command are held,
// and its device-dependent bits usually say which side. When a key-down
// event lacks those bits (some event sources leave them out), the translator
// uses the side it saw in the flags-changed events of the modifier keys.

#ifndef MOZC_MAC_APL_KEY_TRANSLATOR_H_
#define MOZC_MAC_APL_KEY_TRANSLATOR_H_

#include <cstdint>

#include "absl/strings/string_view.h"
#include "apl/core.h"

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

class AplKeyTranslator {
 public:
  // Call for every flags-changed event: a modifier key was pressed or
  // released. |mac_key_code| is the kVK_* code of that key.
  void OnFlagsChanged(uint16_t mac_key_code, uint32_t flags);

  // Returns the KeyInput for a key-down of |mac_key_code| (a kVK_* virtual
  // key code) with |flags| held. |text| is the event's characters, if known.
  // The physical key is empty if the key has no W3C code. For each of
  // Control, Option and Command that |flags| hold, the side comes from
  // |flags|, else from the flags-changed events, else it is unknown (kCtrl,
  // kAlt or kMeta, which the core never takes as an APL shift key).
  apl::KeyInput OnKeyDown(uint16_t mac_key_code, uint32_t flags,
                          absl::string_view text) const;

  // Forgets which side is held. Call it when flags-changed events may have
  // been missed, e.g. when the input method is activated.
  void Clear() { sides_ = 0; }

 private:
  uint32_t sides_ = 0;  // kMacFlag{Left,Right}{Control,Option,Command} bits.
};

}  // namespace mac
}  // namespace mozc

#endif  // MOZC_MAC_APL_KEY_TRANSLATOR_H_
