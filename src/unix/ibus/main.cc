// Copyright 2010-2021, Google Inc.
// Copyright 2026, Dyalog Ltd.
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

#include "unix/ibus/main.h"

#include <cstddef>
#include <cstdio>
#include <iostream>
#include <string>

#include "absl/flags/flag.h"
#include "apl/settings_path.h"
#include "base/init_mozc.h"
#include "base/version.h"
#include "unix/ibus/apl_engine.h"
#include "unix/ibus/engine_interface.h"
#include "unix/ibus/engine_registrar.h"
#include "unix/ibus/ibus_config.h"
#include "unix/ibus/ibus_wrapper.h"
#include "unix/ibus/path_util.h"
#include "unix/ibus/xkb_layouts.h"

ABSL_FLAG(bool, ibus, false, "The engine is started by ibus-daemon");
ABSL_FLAG(bool, xml, false, "Output xml data for the engine.");

namespace mozc {
namespace ibus {
namespace {

// Callback function to the "disconnected" signal to the bus object.
void OnDisconnected(IBusBus* bus, void* null_data) { IbusWrapper::Quit(); }

// Creates a IBusComponent object and add engine(s) to the object.
IbusComponentWrapper GetIbusComponent(bool executed_by_ibus_daemon) {
  IbusComponentWrapper component(kComponentName, kComponentDescription,
                                 mozc::Version::GetMozcVersion(),
                                 kComponentLicense, kComponentAuthor,
                                 kComponentHomepage, "", kComponentTextdomain);
  const std::string icon_path = GetIconPath(kEngineIcon);

  mozc::IbusConfig ibus_config;
  ibus_config.Initialize();
  // Every engine that --xml lists must be registered with the factory. When
  // ibus-daemon starts the engine, it has the engines' details from --xml
  // already and only the names matter, so skip the slow language names.
  ibus_config.AddEngines(
      SystemLayoutEngines(/*with_language_names=*/!executed_by_ibus_daemon));
  for (const Engine& engine : ibus_config.GetConfig().engines()) {
    component.AddEngine(
        engine.name(), engine.longname(), kEngineDescription,
        engine.has_language() ? engine.language() : kEngineLanguage,
        kComponentLicense, kComponentAuthor, icon_path, engine.layout());
  }
  return component;
}

// Initializes ibus components and adds the engine.
void InitIbusComponent(IbusBusWrapper* bus, EngineInterface* engine,
                       bool executed_by_ibus_daemon) {
  // Set callback on disconnected from Ibus.
  constexpr void* null_data = nullptr;
  bus->SignalConnect("disconnected", OnDisconnected, null_data);

  // Bind engine specifications in the user configuration to Ibus engine object.
  IbusComponentWrapper component = GetIbusComponent(executed_by_ibus_daemon);
  const GType type_id = RegisterEngine(engine);
  bus->AddEngines(component.GetEngineNames(), type_id);

  if (executed_by_ibus_daemon) {
    bus->RequestName(kComponentName);
  } else {
    bus->RegisterComponent(&component);
  }
  component.Unref();
}

void OutputXml() {
  IbusConfig ibus_config;
  ibus_config.Initialize();
  // APL IME: after the engines of ibus_config.textproto (by default the one
  // "apl-ime" engine that follows the current layout), one engine per XKB
  // layout. IBus runs this only when it rebuilds its registry cache.
  ibus_config.AddEngines(SystemLayoutEngines());
  std::cout << ibus_config.GetEnginesXml() << std::endl;
}

void RunIbus() {
  IbusWrapper::Init();
  IbusBusWrapper bus;
  // The engine resolves every key in this process: it starts no server and
  // no other process.
  AplEngine engine(apl::DefaultSettingsPath(), kEngineSetup);
  InitIbusComponent(&bus, &engine, absl::GetFlag(FLAGS_ibus));
  IbusWrapper::Main();
}

}  // namespace
}  // namespace ibus
}  // namespace mozc

int main(int argc, char** argv) {
  mozc::InitMozc(argv[0], &argc, &argv);
  if (absl::GetFlag(FLAGS_xml)) {
    mozc::ibus::OutputXml();
    return 0;
  }
  mozc::ibus::RunIbus();
  return 0;
}
