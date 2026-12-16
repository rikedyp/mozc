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
  bool shift_left_ctrl = false;
  bool shift_right_ctrl = true;
  bool shift_meta = false;  // The Windows, Command or Super key, either side.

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
