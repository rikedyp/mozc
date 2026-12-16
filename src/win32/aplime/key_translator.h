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


// Turns a Windows key press into the APL core's KeyInput.
//
// The text service sees each key press as a virtual key, the WM_KEYDOWN
// LPARAM (scan code and extended-key flag) and the state of the modifier
// keys, which Windows reports by side. This file has no Windows headers, so
// that its rules can be tested anywhere.

#ifndef MOZC_WIN32_APLIME_KEY_TRANSLATOR_H_
#define MOZC_WIN32_APLIME_KEY_TRANSLATOR_H_

#include <cstdint>

#include "apl/core.h"

namespace mozc {
namespace win32 {
namespace aplime {

// Which modifier keys are held, as GetKeyState(VK_LSHIFT) etc. report them.
struct ModifierKeys {
  bool left_shift = false;
  bool right_shift = false;
  bool left_ctrl = false;
  bool right_ctrl = false;
  bool left_alt = false;
  bool right_alt = false;
  bool left_win = false;
  bool right_win = false;
};

// The scan code of a WM_KEYDOWN LPARAM (bits 16-23), with 0xE0 in the high
// byte if the extended-key flag (bit 24) is set, as dom_code::FromWinScanCode
// takes it.
uint16_t ScanCodeFromLParam(uint32_t lparam);

// Fills |input| for the press of |virtual_key| with physical key
// |scan_code| (see ScanCodeFromLParam). Returns false, and leaves |input|
// alone, for the modifier keys themselves (Shift, Ctrl, Alt, the Windows
// keys, Caps Lock) and for VK_PACKET and VK_PROCESSKEY, which carry no
// physical key.
//
// |layout_has_altgr| says whether the active keyboard layout has AltGr. On
// such a layout Windows reports a fake Left Ctrl while Right Alt is held, so
// Left Ctrl is dropped whenever Right Alt is held: a real Left Ctrl cannot be
// told from the fake one, and Left Ctrl with AltGr is not a shortcut anyone
// relies on.
//
// |input->code| points into static data, and |input->text| is left empty.
bool TranslateKey(uint32_t virtual_key, uint16_t scan_code,
                  const ModifierKeys& keys, bool layout_has_altgr,
                  apl::KeyInput* input);

}  // namespace aplime
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_APLIME_KEY_TRANSLATOR_H_
