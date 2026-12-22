// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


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

#include <expected>
#include <filesystem>
#include <string>

#include "apl/settings.h"

namespace mozc {
namespace win32 {
namespace aplime {

// Creates |directory| if needed and makes sure it grants ALL APPLICATION
// PACKAGES read access, inherited by the files and directories in it (the
// files already there get it too). The error is a message for a dialog.
std::expected<void, std::string> AllowSandboxedAppsToRead(
    const std::filesystem::path& directory);

// Returns true if |path| grants ALL APPLICATION PACKAGES read access.
bool SandboxedAppsCanRead(const std::filesystem::path& path);

// AllowSandboxedAppsToRead on the file's directory, then apl::SaveSettings.
// The settings program saves through this.
std::expected<void, std::string> SaveSettingsForAllApps(
    const std::filesystem::path& path, const apl::Settings& settings);

}  // namespace aplime
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_APLIME_SETTINGS_ACL_H_
