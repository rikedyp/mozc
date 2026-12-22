// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// Where the APL IME settings file lives for the current user.

#ifndef MOZC_APL_SETTINGS_PATH_H_
#define MOZC_APL_SETTINGS_PATH_H_

#include <filesystem>

namespace mozc {
namespace apl {

inline constexpr char kSettingsFileName[] = "settings.json";

// The per-user settings file: settings.json in the user profile directory
// (~/.config/aplime on Linux). Frontends and settings dialogs pass it to
// LoadSettings(), SaveSettings() and SettingsFile. Empty if the system does not
// say where the profile directory is.
std::filesystem::path DefaultSettingsPath();

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_SETTINGS_PATH_H_
