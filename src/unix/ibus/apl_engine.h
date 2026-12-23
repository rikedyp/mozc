// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The APL IME's IBus engine. It hands each key press to the APL core
// (apl/core.h) and commits the glyph itself.

#ifndef MOZC_UNIX_IBUS_APL_ENGINE_H_
#define MOZC_UNIX_IBUS_APL_ENGINE_H_

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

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
  // Starts a program without waiting for it. |argv| is its path, then its
  // arguments.
  using SpawnFn = std::function<void(const std::vector<std::string>& argv)>;
  // The key of the "Preferences…" property.
  static constexpr char kPreferencesKey[] = "AplPreferences";

  // Reads the settings from |settings_path|, and again whenever the file has
  // changed when the engine is enabled or gains focus. If |setup_path| is not
  // empty, the engine offers a "Preferences…" property (GNOME shows it in the
  // input source menu) that starts that program with |spawn|. It also starts
  // the program, with --report-error, when it finds something wrong in the
  // settings file: once for each time the file changes.
  explicit AplEngine(std::filesystem::path settings_path,
                     std::string setup_path = "",
                     SpawnFn spawn = SpawnDetached);
  ~AplEngine() override;
  AplEngine(const AplEngine&) = delete;
  AplEngine& operator=(const AplEngine&) = delete;

  // Starts |argv| with no shell, detached from the engine.
  static void SpawnDetached(const std::vector<std::string>& argv);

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
  void ReportSettingsError();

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
