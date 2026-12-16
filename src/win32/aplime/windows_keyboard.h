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
// e.g. "0809:{DBD48670-...}{BC87A71D-...}".
std::wstring ImeProfileString(uint16_t langid);

// Reads the traits of the layout in the layout DLL |dll_name| (a file in
// System32, e.g. "kbduk.dll"). Exposed for tests.
LayoutTraits ReadLayoutDll(const std::wstring& dll_name);

}  // namespace aplime
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_APLIME_WINDOWS_KEYBOARD_H_
