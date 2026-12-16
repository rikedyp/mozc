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

// What the APL input method does with each key event, in plain C++: the
// InputMethodKit controller (apl_input_controller.mm) hands every event here
// and carries out the result. It runs the APL core (apl/core.h) in process:
// there is no server, no IPC and no renderer.
//
// IMK makes one controller per client application, but there is one keyboard
// and one settings file, so the app keeps a single AplKeyHandler.

#ifndef MOZC_MAC_APL_KEY_HANDLER_H_
#define MOZC_MAC_APL_KEY_HANDLER_H_

#include <cstdint>
#include <filesystem>

#include "absl/strings/string_view.h"
#include "apl/core.h"
#include "apl/settings.h"
#include "mac/apl_key_translator.h"

namespace mozc {
namespace mac {

class AplKeyHandler {
 public:
  // Reads the settings from |settings_path|, and again whenever the file has
  // changed when the input method is activated.
  explicit AplKeyHandler(std::filesystem::path settings_path);
  AplKeyHandler(const AplKeyHandler&) = delete;
  AplKeyHandler& operator=(const AplKeyHandler&) = delete;

  // The input method became active for a client (it gained focus). The
  // modifier keys may have changed while another client or input source had
  // the keyboard, and the settings file may have changed.
  void Activate();
  void Deactivate();

  // A modifier key was pressed or released.
  void OnFlagsChanged(uint16_t mac_key_code, uint32_t flags);

  // What to do with a key-down: commit text, or leave the key to the
  // application.
  apl::Action OnKeyDown(uint16_t mac_key_code, uint32_t flags,
                        absl::string_view text);

  // Applies the settings file if it changed.
  void ReloadSettings();
  const apl::Core& core() const { return core_; }
  const std::filesystem::path& settings_path() const {
    return settings_file_.path();
  }

 private:
  apl::SettingsFile settings_file_;
  apl::Core core_;
  AplKeyTranslator translator_;
};

}  // namespace mac
}  // namespace mozc

#endif  // MOZC_MAC_APL_KEY_HANDLER_H_
