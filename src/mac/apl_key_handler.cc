// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "mac/apl_key_handler.h"

#include <cstdint>
#include <filesystem>
#include <utility>

#include "absl/strings/string_view.h"
#include "apl/core.h"
#include "apl/settings.h"

namespace mozc {
namespace mac {

AplKeyHandler::AplKeyHandler(std::filesystem::path settings_path)
    : settings_file_(std::move(settings_path)) {
  ReloadSettings();
}

void AplKeyHandler::ReloadSettings() {
  settings_file_.ReloadIfChanged();
  if (!(core_.settings() == settings_file_.settings())) {
    core_.SetSettings(settings_file_.settings());
  }
}

void AplKeyHandler::Activate() {
  translator_.Clear();
  core_.Reset();
  ReloadSettings();
}

void AplKeyHandler::Deactivate() {
  translator_.Clear();
  core_.Reset();
}

void AplKeyHandler::OnFlagsChanged(uint16_t mac_key_code, uint32_t flags) {
  translator_.OnFlagsChanged(mac_key_code, flags);
}

apl::Action AplKeyHandler::OnKeyDown(uint16_t mac_key_code, uint32_t flags,
                                     absl::string_view text,
                                     bool iso_keyboard) {
  return core_.HandleKey(
      translator_.OnKeyDown(mac_key_code, flags, text, iso_keyboard));
}

}  // namespace mac
}  // namespace mozc
