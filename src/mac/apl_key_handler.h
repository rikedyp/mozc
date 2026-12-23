// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// What the APL input method does with each key event, in plain C++: the
// InputMethodKit controller (apl_input_controller.mm) hands every event here
// and carries out the result. It runs the APL core (apl/core.h) in process.
//
// IMK makes one controller per client application, but there is one keyboard
// and one settings file, so the app keeps a single AplKeyHandler.

#ifndef MOZC_MAC_APL_KEY_HANDLER_H_
#define MOZC_MAC_APL_KEY_HANDLER_H_

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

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
  // application. See AplKeyTranslator::OnKeyDown for |iso_keyboard|.
  apl::Action OnKeyDown(uint16_t mac_key_code, uint32_t flags,
                        std::string_view text, bool iso_keyboard = false);

  // Applies the settings file if it changed.
  void ReloadSettings();
  // What was wrong with the settings file, once for each time it changes. See
  // apl::SettingsFile::TakeError().
  std::string TakeSettingsError() { return settings_file_.TakeError(); }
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
