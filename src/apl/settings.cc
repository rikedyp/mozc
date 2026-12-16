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

#include "apl/settings.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>

#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace apl {
namespace {

namespace fs = std::filesystem;

// |path| in UTF-8, for messages. (fs::path::string() can throw on Windows.)
std::string ForLog(const fs::path& path) {
  const std::u8string utf8 = path.u8string();
  return std::string(utf8.begin(), utf8.end());
}

// Reads the whole file. NotFound if it does not exist.
absl::StatusOr<std::string> ReadFile(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    std::error_code ec;
    if (!fs::exists(path, ec) && !ec) {
      return absl::NotFoundError(absl::StrCat(ForLog(path), " not found"));
    }
    return absl::UnavailableError(
        absl::StrCat("cannot open ", ForLog(path)));
  }
  std::string content((std::istreambuf_iterator<char>(in)),
                      std::istreambuf_iterator<char>());
  if (in.bad()) {
    return absl::DataLossError(absl::StrCat("cannot read ", ForLog(path)));
  }
  return content;
}

absl::StatusOr<config::Config> ReadConfig(const fs::path& path) {
  absl::StatusOr<std::string> content = ReadFile(path);
  if (!content.ok()) {
    return content.status();
  }
  config::Config config;
  if (!config.ParseFromString(*content)) {
    return absl::DataLossError(
        absl::StrCat(ForLog(path), " is not a valid settings file"));
  }
  return config;
}

}  // namespace

Settings SettingsFromConfig(const config::Config& config) {
  Settings settings;
  if (!config.has_apl_config()) {
    return settings;
  }
  const config::Config::AplConfig& apl = config.apl_config();
  if (apl.has_layout()) settings.layout = apl.layout();
  if (apl.has_shift_altgr()) settings.shift_right_alt = apl.shift_altgr();
  if (apl.has_shift_left_ctrl()) settings.shift_left_ctrl = apl.shift_left_ctrl();
  if (apl.has_shift_right_ctrl()) {
    settings.shift_right_ctrl = apl.shift_right_ctrl();
  }
  if (apl.has_shift_meta()) settings.shift_meta = apl.shift_meta();
  if (apl.has_prefix_key()) settings.prefix_key = apl.prefix_key();
  return settings;
}

void SetSettingsInConfig(const Settings& settings, config::Config* config) {
  config::Config::AplConfig* apl = config->mutable_apl_config();
  apl->set_layout(settings.layout);
  apl->set_shift_altgr(settings.shift_right_alt);
  apl->set_shift_left_ctrl(settings.shift_left_ctrl);
  apl->set_shift_right_ctrl(settings.shift_right_ctrl);
  apl->set_shift_meta(settings.shift_meta);
  apl->set_prefix_key(settings.prefix_key);
}

absl::StatusOr<Settings> LoadSettings(const fs::path& path) {
  absl::StatusOr<config::Config> config = ReadConfig(path);
  if (absl::IsNotFound(config.status())) {
    return Settings();
  }
  if (!config.ok()) {
    return config.status();
  }
  return SettingsFromConfig(*config);
}

absl::Status SaveSettings(const fs::path& path, const Settings& settings) {
  absl::StatusOr<config::Config> config = ReadConfig(path);
  if (!config.ok()) {
    if (!absl::IsNotFound(config.status())) {
      // Replace a broken file rather than refuse to save.
      LOG(WARNING) << "Replacing the settings file: " << config.status();
    }
    config = config::Config();
  }
  SetSettingsInConfig(settings, &*config);

  std::error_code ec;
  const fs::path dir = path.parent_path();
  if (!dir.empty() && !fs::exists(dir, ec)) {
    fs::create_directories(dir, ec);
    if (ec) {
      return absl::UnavailableError(absl::StrCat(
          "cannot create ", ForLog(dir), ": ", ec.message()));
    }
#ifndef _WIN32
    fs::permissions(dir, fs::perms::owner_all, ec);
#endif  // _WIN32
  }

  fs::path tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
      return absl::UnavailableError(
          absl::StrCat("cannot write ", ForLog(tmp)));
    }
    const std::string content = config->SerializeAsString();
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.close();
    if (!out) {
      fs::remove(tmp, ec);
      return absl::DataLossError(absl::StrCat("cannot write ", ForLog(tmp)));
    }
  }
  fs::rename(tmp, path, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return absl::UnavailableError(
        absl::StrCat("cannot replace ", ForLog(path), ": ", ec.message()));
  }
  return absl::OkStatus();
}

SettingsFile::SettingsFile(fs::path path) : path_(std::move(path)) {}

bool SettingsFile::ReloadIfChanged() {
  std::error_code ec;
  const bool exists = fs::exists(path_, ec) && !ec;
  fs::file_time_type mtime;
  uintmax_t size = 0;
  if (exists) {
    mtime = fs::last_write_time(path_, ec);
    size = ec ? 0 : fs::file_size(path_, ec);
  }
  if (loaded_ && exists == exists_ &&
      (!exists || (mtime == mtime_ && size == size_))) {
    return false;
  }
  loaded_ = true;
  exists_ = exists;
  mtime_ = mtime;
  size_ = size;

  absl::StatusOr<Settings> settings = LoadSettings(path_);
  if (!settings.ok()) {
    LOG(ERROR) << "Using the default APL settings: " << settings.status();
    settings = Settings();
  }
  if (*settings == settings_) {
    return false;
  }
  settings_ = *std::move(settings);
  return true;
}

}  // namespace apl
}  // namespace mozc
