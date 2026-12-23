// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/ibus/apl_engine.h"

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "apl/core.h"
#include "apl/settings.h"
#include "unix/ibus/ibus_header.h"
#include "unix/ibus/ibus_wrapper.h"

namespace mozc {
namespace ibus {

AplEngine::AplEngine(std::filesystem::path settings_path,
                     std::string setup_path, SpawnFn spawn)
    : setup_path_(std::move(setup_path)),
      spawn_(std::move(spawn)),
      settings_file_(std::move(settings_path)) {
  ReloadSettings();
  if (!setup_path_.empty()) {
    IbusPropertyWrapper preferences(kPreferencesKey, PROP_TYPE_NORMAL,
                                    "Preferences…", "" /* icon */,
                                    PROP_STATE_UNCHECKED, nullptr);
    properties_.Append(&preferences);
  }
  // Keep the list alive across ibus_engine_register_properties() calls.
  properties_.RefSink();
}

AplEngine::~AplEngine() { properties_.Unref(); }

void AplEngine::SpawnDetached(const std::vector<std::string>& argv) {
  std::vector<char*> args;
  for (const std::string& arg : argv) {
    args.push_back(const_cast<char*>(arg.c_str()));
  }
  args.push_back(nullptr);
  GError* error = nullptr;
  // Without G_SPAWN_DO_NOT_REAP_CHILD, GLib reaps the program itself, so it
  // is not left as a zombie child of the engine.
  if (!g_spawn_async(nullptr, args.data(), nullptr, G_SPAWN_DEFAULT, nullptr,
                     nullptr, nullptr, &error)) {
    std::cerr << "Cannot start " << args[0] << ": " << error->message
              << std::endl;
    g_error_free(error);
  }
}

void AplEngine::RegisterProperties(IbusEngineWrapper* engine) {
  if (engine != nullptr) {
    engine->RegisterProperties(&properties_);
  }
}

void AplEngine::PropertyActivate(IbusEngineWrapper* engine,
                                 const char* property_name,
                                 uint property_state) {
  if (property_name == nullptr ||
      std::string_view(property_name) != kPreferencesKey ||
      setup_path_.empty() || !spawn_) {
    return;
  }
  // The program shows what is wrong with the settings file, if anything. Take
  // the error, so that it is not reported again when the program gets focus.
  ReloadSettings();
  settings_file_.TakeError();
  spawn_({setup_path_});
}

void AplEngine::ReportSettingsError() {
  // The program reads the file again and shows what is wrong with it itself.
  if (!settings_file_.TakeError().empty() && !setup_path_.empty() && spawn_) {
    spawn_({setup_path_, "--report-error"});
  }
}

void AplEngine::ReloadSettings() {
  settings_file_.ReloadIfChanged();
  if (!(core_.settings() == settings_file_.settings())) {
    core_.SetSettings(settings_file_.settings());
  }
}

void AplEngine::Enable(IbusEngineWrapper* engine) {
  tracker_.Clear();
  core_.Reset();
  ReloadSettings();
  ReportSettingsError();
  RegisterProperties(engine);
}

void AplEngine::Disable(IbusEngineWrapper* engine) {
  tracker_.Clear();
  core_.Reset();
}

void AplEngine::FocusIn(IbusEngineWrapper* engine) {
  tracker_.Clear();
  core_.Reset();
  ReloadSettings();
  ReportSettingsError();
  RegisterProperties(engine);
}

void AplEngine::FocusOut(IbusEngineWrapper* engine) {
  tracker_.Clear();
  core_.Reset();
  is_password_field_ = false;
}

void AplEngine::Reset(IbusEngineWrapper* engine) { core_.Reset(); }

void AplEngine::SetContentType(IbusEngineWrapper* engine, uint purpose,
                               uint hints) {
  is_password_field_ = (purpose == IBUS_INPUT_PURPOSE_PASSWORD ||
                        purpose == IBUS_INPUT_PURPOSE_PIN);
}

bool AplEngine::ProcessKeyEvent(IbusEngineWrapper* engine, uint keyval,
                                uint keycode, uint state) {
  // The tracker sees every event, so that it knows which modifiers are held
  // even after typing in a password field.
  apl::KeyInput input;
  if (!tracker_.Translate(keyval, keycode, state, &input)) {
    return false;
  }
  // A password field gets plain typing only.
  if (is_password_field_) {
    return false;
  }
  const apl::Action action = core_.HandleKey(input);
  switch (action.kind) {
    case apl::Action::Kind::kPassThrough:
      return false;
    case apl::Action::Kind::kCommit:
      engine->CommitText(action.text);
      return true;
  }
  return false;
}

}  // namespace ibus
}  // namespace mozc
