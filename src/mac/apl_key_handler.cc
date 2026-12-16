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
                                     absl::string_view text) {
  return core_.HandleKey(translator_.OnKeyDown(mac_key_code, flags, text));
}

}  // namespace mac
}  // namespace mozc
