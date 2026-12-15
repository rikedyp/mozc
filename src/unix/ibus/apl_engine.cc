// SPIKE C: an IBus engine that only does APL input.

#include "unix/ibus/apl_engine.h"

#include <sys/stat.h>

#include <optional>
#include <string>

#include "absl/strings/string_view.h"
#include "apl/default_config.h"
#include "apl/layout.h"
#include "apl/shift_resolver.h"
#include "base/config_file_stream.h"
#include "config/config_handler.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/ibus/ibus_header.h"

namespace mozc {
namespace ibus {

AplEngine::AplEngine() = default;

void AplEngine::ReloadConfigIfChanged() {
  const std::string path = ConfigFileStream::GetFileName(
      config::ConfigHandler::GetConfigFileNameForTesting());
  struct stat st = {};
  const bool exists = ::stat(path.c_str(), &st) == 0;
  if (config_loaded_ && exists == config_exists_ &&
      (!exists || (st.st_mtim.tv_sec == config_mtime_.tv_sec &&
                   st.st_mtim.tv_nsec == config_mtime_.tv_nsec &&
                   st.st_size == config_size_))) {
    return;
  }
  config_loaded_ = true;
  config_exists_ = exists;
  config_mtime_ = st.st_mtim;
  config_size_ = st.st_size;

  config::ConfigHandler::Reload();
  config::Config config = config::ConfigHandler::GetCopiedConfig();
  apl_config_ = config.apl_config();
  // Nobody writes the default layout into config1.db in this design (the
  // engine never writes the profile), so the default is applied in memory
  // whenever the file does not name a layout. An explicitly empty layout
  // still turns APL input off.
  if (!apl_config_.has_layout()) {
    apl_config_.set_layout(apl::kDefaultLayout);
  }
  layout_ = apl_config_.layout().empty()
                ? nullptr
                : apl::Layout::Get(apl_config_.layout());

  KeyEventHandler::AplShiftKeys keys;
  if (layout_ != nullptr) {
    keys.altgr = apl_config_.shift_altgr();
    keys.left_ctrl = apl_config_.shift_left_ctrl();
    keys.right_ctrl = apl_config_.shift_right_ctrl();
    keys.meta = apl_config_.shift_meta();
  }
  key_event_handler_.SetAplShiftKeys(keys);
}

void AplEngine::Enable(IbusEngineWrapper* engine) {
  key_event_handler_.ClearAplShift();
  ReloadConfigIfChanged();
}

void AplEngine::Disable(IbusEngineWrapper* engine) {
  key_event_handler_.ClearAplShift();
}

void AplEngine::FocusIn(IbusEngineWrapper* engine) {
  key_event_handler_.ClearAplShift();
  ReloadConfigIfChanged();
}

void AplEngine::FocusOut(IbusEngineWrapper* engine) {
  key_event_handler_.ClearAplShift();
  is_password_field_ = false;
}

void AplEngine::Reset(IbusEngineWrapper* engine) {}

void AplEngine::SetContentType(IbusEngineWrapper* engine, uint purpose,
                               uint hints) {
  is_password_field_ = (purpose == IBUS_INPUT_PURPOSE_PASSWORD ||
                        purpose == IBUS_INPUT_PURPOSE_PIN);
}

bool AplEngine::ProcessKeyEvent(IbusEngineWrapper* engine, uint keyval,
                                uint keycode, uint modifiers) {
  if (is_password_field_ || layout_ == nullptr) {
    return false;
  }
  commands::KeyEvent key;
  if (!key_event_handler_.GetAplShiftKeyEvent(keyval, keycode, modifiers,
                                              &key)) {
    return false;
  }
  const std::optional<absl::string_view> glyph =
      apl::ResolveShiftedGlyph(key, apl_config_, *layout_);
  if (!glyph.has_value()) {
    return false;
  }
  engine->CommitText(*glyph);
  return true;
}

}  // namespace ibus
}  // namespace mozc
