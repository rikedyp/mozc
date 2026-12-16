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

// The APL IME's IBus engine. It hands each key press to the APL core
// (apl/core.h) and commits the glyph itself: there is no server, no socket
// and no candidate window process.

#ifndef MOZC_UNIX_IBUS_APL_ENGINE_H_
#define MOZC_UNIX_IBUS_APL_ENGINE_H_

#include <filesystem>
#include <functional>
#include <string>

#include "apl/core.h"
#include "apl/settings.h"
#include "unix/ibus/apl_key_tracker.h"
#include "unix/ibus/engine_interface.h"
#include "unix/ibus/ibus_header.h"
#include "unix/ibus/ibus_wrapper.h"

namespace mozc {
namespace ibus {

class AplEngine : public EngineInterface {
 public:
  // Starts a program, given its path, without waiting for it.
  using SpawnFn = std::function<void(const std::string& path)>;
  // The key of the "Preferences…" property.
  static constexpr char kPreferencesKey[] = "AplPreferences";

  // Reads the settings from |settings_path|, and again whenever the file has
  // changed when the engine is enabled or gains focus. If |setup_path| is not
  // empty, the engine offers a "Preferences…" property (GNOME shows it in the
  // input source menu) that starts that program with |spawn|.
  explicit AplEngine(std::filesystem::path settings_path,
                     std::string setup_path = "",
                     SpawnFn spawn = SpawnDetached);
  ~AplEngine() override;
  AplEngine(const AplEngine&) = delete;
  AplEngine& operator=(const AplEngine&) = delete;

  // Starts |path| with no arguments and no shell, detached from the engine.
  static void SpawnDetached(const std::string& path);

  void Enable(IbusEngineWrapper* engine) override;
  void Disable(IbusEngineWrapper* engine) override;
  void FocusIn(IbusEngineWrapper* engine) override;
  void FocusOut(IbusEngineWrapper* engine) override;
  void Reset(IbusEngineWrapper* engine) override;
  bool ProcessKeyEvent(IbusEngineWrapper* engine, uint keyval, uint keycode,
                       uint state) override;
  void PropertyActivate(IbusEngineWrapper* engine, const char* property_name,
                        uint property_state) override;
  void SetContentType(IbusEngineWrapper* engine, uint purpose,
                      uint hints) override;

  // Nothing to do: there is no candidate list.
  void CandidateClicked(IbusEngineWrapper*, uint, uint, uint) override {}
  void CursorDown(IbusEngineWrapper*) override {}
  void CursorUp(IbusEngineWrapper*) override {}
  void PageDown(IbusEngineWrapper*) override {}
  void PageUp(IbusEngineWrapper*) override {}
  void PropertyHide(IbusEngineWrapper*, const char*) override {}
  void PropertyShow(IbusEngineWrapper*, const char*) override {}
  void SetCapabilities(IbusEngineWrapper*, uint) override {}
  void SetCursorLocation(IbusEngineWrapper*, int, int, int, int) override {}

  // Applies the settings file if it changed. Public for tests.
  void ReloadSettings();
  const apl::Core& core() const { return core_; }
  IBusPropList* properties() { return properties_.GetPropList(); }

 private:
  void RegisterProperties(IbusEngineWrapper* engine);

  std::string setup_path_;
  SpawnFn spawn_;
  IbusPropListWrapper properties_;
  apl::SettingsFile settings_file_;
  apl::Core core_;
  AplKeyTracker tracker_;
  bool is_password_field_ = false;
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_APL_ENGINE_H_
