// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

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
#include "absl/strings/string_view.h"
#include "nlohmann/json.hpp"

namespace mozc {
namespace apl {
namespace {

namespace fs = std::filesystem;

// Keeps the keys in the order they have in the file.
using Json = nlohmann::ordered_json;

struct StringSetting {
  const char* key;
  std::string Settings::*field;
};
constexpr StringSetting kStringSettings[] = {
    {"layout", &Settings::layout},
    {"prefix_key", &Settings::prefix_key},
};

struct BoolSetting {
  const char* key;
  bool Settings::*field;
};
constexpr BoolSetting kBoolSettings[] = {
    {"shift_right_alt", &Settings::shift_right_alt},
    {"shift_left_alt", &Settings::shift_left_alt},
    {"shift_left_ctrl", &Settings::shift_left_ctrl},
    {"shift_right_ctrl", &Settings::shift_right_ctrl},
    {"shift_meta", &Settings::shift_meta},
    {"shift_caps_lock", &Settings::shift_caps_lock},
};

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

// Reads the file's JSON object. This code runs inside other people's
// applications, so nothing here may throw on a bad file.
absl::StatusOr<Json> ReadJson(const fs::path& path) {
  absl::StatusOr<std::string> content = ReadFile(path);
  if (!content.ok()) {
    return content.status();
  }
  Json json = Json::parse(*content, /*cb=*/nullptr, /*allow_exceptions=*/false);
  if (!json.is_object()) {  // Also if it is not JSON at all.
    return absl::DataLossError(
        absl::StrCat(ForLog(path), " is not a valid settings file"));
  }
  return json;
}

absl::Status WrongType(const fs::path& path, absl::string_view key,
                       absl::string_view type) {
  return absl::DataLossError(
      absl::StrCat(ForLog(path), ": \"", key, "\" is not a ", type));
}

}  // namespace

absl::StatusOr<Settings> LoadSettings(const fs::path& path) {
  absl::StatusOr<Json> json = ReadJson(path);
  if (absl::IsNotFound(json.status())) {
    return Settings();
  }
  if (!json.ok()) {
    return json.status();
  }
  Settings settings;
  for (const auto& [key, field] : kStringSettings) {
    if (const auto it = json->find(key); it != json->end()) {
      if (!it->is_string()) {
        return WrongType(path, key, "string");
      }
      settings.*field = it->get_ref<const std::string&>();
    }
  }
  for (const auto& [key, field] : kBoolSettings) {
    if (const auto it = json->find(key); it != json->end()) {
      if (!it->is_boolean()) {
        return WrongType(path, key, "true or false value");
      }
      settings.*field = it->get<bool>();
    }
  }
  return settings;
}

absl::Status SaveSettings(const fs::path& path, const Settings& settings) {
  absl::StatusOr<Json> json = ReadJson(path);
  if (!json.ok()) {
    if (!absl::IsNotFound(json.status())) {
      // Replace a broken file rather than refuse to save.
      LOG(WARNING) << "Replacing the settings file: " << json.status();
    }
    json = Json::object();
  }
  for (const auto& [key, field] : kStringSettings) {
    (*json)[key] = settings.*field;
  }
  for (const auto& [key, field] : kBoolSettings) {
    (*json)[key] = settings.*field;
  }
  // Text that is not UTF-8 is replaced: by default dump() throws on it.
  const std::string content =
      json->dump(/*indent=*/2, ' ', /*ensure_ascii=*/false,
                 Json::error_handler_t::replace) +
      "\n";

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
