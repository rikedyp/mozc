// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


// The real KeyboardSystem: reads the person's keyboard setup from the
// registry and TSF, reads keyboard layouts from their layout DLLs, and runs
// the two documented repair calls. Used by the settings program, never by
// the text service (which runs inside every app, sandboxed ones included).
// Needs COM initialised on the calling thread.

#ifndef MOZC_WIN32_APLIME_WINDOWS_KEYBOARD_H_
#define MOZC_WIN32_APLIME_WINDOWS_KEYBOARD_H_

#include <cstdint>
#include <string>

#include "win32/aplime/layout_check.h"

namespace mozc {
namespace win32 {
namespace aplime {

class WindowsKeyboard : public KeyboardSystem {
 public:
  KeyboardSetup ReadSetup() override;
  LayoutTraits ReadLayout(uint32_t klid) override;
  bool RemoveImeFromKeyboardList(uint16_t langid) override;
  bool SwitchImeOn(uint16_t langid) override;
};

// The IME's profile as InstallLayoutOrTip and the language list name it,
// e.g. "0809:{B8181C8C-...}{C5331520-...}".
std::wstring ImeProfileString(uint16_t langid);

// Reads the traits of the layout in the layout DLL |dll_name| (a file in
// System32, e.g. "kbduk.dll"). Exposed for tests.
LayoutTraits ReadLayoutDll(const std::wstring& dll_name);

}  // namespace aplime
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_APLIME_WINDOWS_KEYBOARD_H_
