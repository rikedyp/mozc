// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// APL IME settings, and the one loader and saver of the settings file.
//
// Every frontend and every settings dialog reads and writes the settings
// through these functions; none of them touches the file by its own means.
// The file is the per-user config1.db (a serialized config::Config) and the
// settings are its apl_config; other fields in it are kept as they are.
//
// A frontend keeps a SettingsFile and calls ReloadIfChanged() when it gains
// focus, so a change made in a dialog applies at the next focus change, with
// no restart and no message between processes.

#ifndef MOZC_APL_SETTINGS_H_
#define MOZC_APL_SETTINGS_H_

#include <cstdint>
#include <filesystem>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace apl {

// The layout used when the settings do not name one.
inline constexpr absl::string_view kDefaultLayout = "en-GB";

struct Settings {
  // Locale of the APL layout, e.g. "en-GB". Empty turns APL input off. A
  // locale the core has no layout for also leaves APL input off.
  std::string layout = std::string(kDefaultLayout);

  // Which keys act as the APL shift key. Any combination may be on. Right
  // Ctrl is the default on every platform; a few keyboard layouts use it
  // themselves and need another choice.
  bool shift_right_alt = false;  // Also AltGr.
  bool shift_left_alt = false;
  bool shift_left_ctrl = false;
  bool shift_right_ctrl = true;
  // The Command or Super key, either side. It has no effect on Windows,
  // which keeps too many Windows-key chords for itself.
  bool shift_meta = false;
  // Caps Lock, held like the others; it then no longer locks capitals.
  // Windows only. It has no effect on Linux, where an input method cannot
  // stop the key locking capitals, or on macOS, which is not known to report
  // how long the key is held.
  bool shift_caps_lock = false;

  // True if any APL shift key is on.
  bool AnyShiftKey() const {
    return shift_right_alt || shift_left_alt || shift_left_ctrl ||
           shift_right_ctrl || shift_meta || shift_caps_lock;
  }

  // The prefix key, as the character it types, e.g. "`". Empty for none.
  // Stored, and shown by the dialogs; prefix input itself comes later.
  std::string prefix_key;

  bool operator==(const Settings& other) const = default;
};

// Reads the settings from config.apl_config. A field that is not set keeps
// its Settings default, so an empty Config gives Settings().
Settings SettingsFromConfig(const config::Config& config);

// Sets every apl_config field of |config| from |settings|, so that the file
// records exactly what was chosen. Other fields are left alone.
void SetSettingsInConfig(const Settings& settings, config::Config* config);

// Loads the settings from the file at |path| (UTF-8). A missing file gives
// Settings(). A file that cannot be read or parsed is an error.
absl::StatusOr<Settings> LoadSettings(const std::filesystem::path& path);

// Saves |settings| to the file at |path|, keeping the file's other fields.
// The directory is created if needed (readable by the owner only, on Linux
// and macOS), and the file is replaced atomically, so a frontend never reads
// half a file.
absl::Status SaveSettings(const std::filesystem::path& path,
                          const Settings& settings);

// The settings file of one frontend: loads it, and loads it again when it
// changes on disk.
class SettingsFile {
 public:
  explicit SettingsFile(std::filesystem::path path);

  // Loads the file if it changed since the last call (or on the first call).
  // Returns true if settings() changed. If the file cannot be loaded, the
  // settings become Settings().
  bool ReloadIfChanged();

  const Settings& settings() const { return settings_; }
  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
  Settings settings_;
  bool loaded_ = false;
  bool exists_ = false;
  std::filesystem::file_time_type mtime_;
  uintmax_t size_ = 0;
};

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_SETTINGS_H_
