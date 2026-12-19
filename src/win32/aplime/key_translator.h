// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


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
  // The Caps Lock key is held (the high bit of GetKeyState(VK_CAPITAL)), not
  // whether the lock is on.
  bool caps_lock = false;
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
