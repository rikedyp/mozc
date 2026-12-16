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

#include "unix/ibus/apl_engine.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include "absl/log/log.h"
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

void AplEngine::SpawnDetached(const std::string& path) {
  char* argv[] = {const_cast<char*>(path.c_str()), nullptr};
  GError* error = nullptr;
  // Without G_SPAWN_DO_NOT_REAP_CHILD, GLib reaps the program itself, so it
  // is not left as a zombie child of the engine.
  if (!g_spawn_async(nullptr, argv, nullptr, G_SPAWN_DEFAULT, nullptr,
                     nullptr, nullptr, &error)) {
    LOG(ERROR) << "Cannot start " << path << ": " << error->message;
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
  spawn_(setup_path_);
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
