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


// Saving the settings file so that sandboxed apps can read it.
//
// The text service runs inside every app, including sandboxed (AppContainer)
// ones such as Start search. Those can read the settings file only if it
// grants read access to ALL APPLICATION PACKAGES. apl::SaveSettings replaces
// the file atomically (a temporary file, then a rename), so an access entry
// on the file itself would be lost on every save. Instead the settings
// directory gets an inheritable entry: the temporary file inherits it when it
// is created, and keeps it through the rename, so the file is never without
// it.

#ifndef MOZC_WIN32_APLIME_SETTINGS_ACL_H_
#define MOZC_WIN32_APLIME_SETTINGS_ACL_H_

#include <filesystem>

#include "absl/status/status.h"
#include "apl/settings.h"

namespace mozc {
namespace win32 {
namespace aplime {

// Creates |directory| if needed and makes sure it grants ALL APPLICATION
// PACKAGES read access, inherited by the files and directories in it (the
// files already there get it too).
absl::Status AllowSandboxedAppsToRead(const std::filesystem::path& directory);

// Returns true if |path| grants ALL APPLICATION PACKAGES read access.
bool SandboxedAppsCanRead(const std::filesystem::path& path);

// AllowSandboxedAppsToRead on the file's directory, then apl::SaveSettings.
// The settings program saves through this.
absl::Status SaveSettingsForAllApps(const std::filesystem::path& path,
                                    const apl::Settings& settings);

}  // namespace aplime
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_APLIME_SETTINGS_ACL_H_
