// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// APL IME settings, and the one loader and saver of the settings file.
//
// Every frontend and every settings dialog reads and writes the settings
// through these functions; none of them touches the file by its own means.
// The file is the per-user settings.json: one JSON object, whose keys are the
// members of Settings. A key that is missing keeps its default, and keys this
// version does not know are kept when it saves.
//
// A frontend keeps a SettingsFile and calls ReloadIfChanged() when it gains
// focus, so a change made in a dialog applies at the next focus change, with
// no restart and no message between processes.

#ifndef MOZC_APL_SETTINGS_H_
#define MOZC_APL_SETTINGS_H_

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace mozc {
namespace apl {

// The layout used when the settings do not name one.
inline constexpr std::string_view kDefaultLayout = "en-GB";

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
  // Caps Lock, held like the others; it does not lock capitals while it is an
  // APL shift key. Windows only: it has no effect on Linux or macOS.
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

// What LoadSettings() found.
struct LoadedSettings {
  // Everything that could be read, and the default for the rest.
  Settings settings;
  // What could not be read, as a message for the log or a dialog. Empty if
  // nothing was wrong.
  std::string error;
};

// Loads the settings from the file at |path| (UTF-8). A missing file gives
// Settings() and is not an error. A file that cannot be read or is not a JSON
// object gives Settings() and an error. A value of the wrong type leaves that
// setting at its default and does not affect the others; the error names each
// such key.
LoadedSettings LoadSettings(const std::filesystem::path& path);

// Saves |settings| to the file at |path|, keeping the file's other keys. Every
// setting is written, so that the file records exactly what was chosen.
// The directory is created if needed (readable by the owner only, on Linux
// and macOS), and the file is replaced atomically, so a frontend never reads
// half a file.
std::expected<void, std::string> SaveSettings(
    const std::filesystem::path& path, const Settings& settings);

// The settings file of one frontend: loads it, and loads it again when it
// changes on disk.
class SettingsFile {
 public:
  explicit SettingsFile(std::filesystem::path path);

  // Loads the file if it changed since the last call (or on the first call).
  // Returns true if settings() changed. What cannot be read gets its default,
  // as with LoadSettings(), and TakeError() then says what was wrong.
  bool ReloadIfChanged();

  // The error of the last load, or empty if there was none or it has been
  // taken already. So a caller that shows it does so once for each time the
  // file changes, however often focus moves.
  std::string TakeError() { return std::exchange(error_, std::string()); }

  const Settings& settings() const { return settings_; }
  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
  Settings settings_;
  std::string error_;
  bool loaded_ = false;
  bool exists_ = false;
  std::filesystem::file_time_type mtime_;
  uintmax_t size_ = 0;
};

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_SETTINGS_H_
