// SPIKE C: an IBus engine that only does APL input. No Mozc session, client,
// server, converter, preedit, candidate window or property menu.

#ifndef MOZC_UNIX_IBUS_APL_ENGINE_H_
#define MOZC_UNIX_IBUS_APL_ENGINE_H_

#include <sys/stat.h>

#include "apl/layout.h"
#include "protocol/config.pb.h"
#include "unix/ibus/engine_interface.h"
#include "unix/ibus/ibus_wrapper.h"
#include "unix/ibus/key_event_handler.h"

namespace mozc {
namespace ibus {

class AplEngine : public EngineInterface {
 public:
  AplEngine();
  AplEngine(const AplEngine&) = delete;
  AplEngine& operator=(const AplEngine&) = delete;

  // The signals that matter.
  void Enable(IbusEngineWrapper* engine) override;
  void Disable(IbusEngineWrapper* engine) override;
  void FocusIn(IbusEngineWrapper* engine) override;
  void FocusOut(IbusEngineWrapper* engine) override;
  void Reset(IbusEngineWrapper* engine) override;
  bool ProcessKeyEvent(IbusEngineWrapper* engine, uint keyval, uint keycode,
                       uint state) override;
  void SetContentType(IbusEngineWrapper* engine, uint purpose,
                      uint hints) override;

  // Nothing to do: there is no candidate window and no property menu.
  void CandidateClicked(IbusEngineWrapper*, uint, uint, uint) override {}
  void CursorDown(IbusEngineWrapper*) override {}
  void CursorUp(IbusEngineWrapper*) override {}
  void PageDown(IbusEngineWrapper*) override {}
  void PageUp(IbusEngineWrapper*) override {}
  void PropertyActivate(IbusEngineWrapper*, const char*, uint) override {}
  void PropertyHide(IbusEngineWrapper*, const char*) override {}
  void PropertyShow(IbusEngineWrapper*, const char*) override {}
  void SetCapabilities(IbusEngineWrapper*, uint) override {}
  void SetCursorLocation(IbusEngineWrapper*, int, int, int, int) override {}

 private:
  // Re-reads Config.apl_config from config1.db if the file changed on disk
  // (or on the first call). Never writes the file.
  void ReloadConfigIfChanged();

  KeyEventHandler key_event_handler_;
  config::Config::AplConfig apl_config_;
  const apl::Layout* layout_ = nullptr;  // nullptr: APL input is off.
  bool is_password_field_ = false;

  bool config_loaded_ = false;
  bool config_exists_ = false;
  struct timespec config_mtime_ = {};
  off_t config_size_ = 0;
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_APL_ENGINE_H_
