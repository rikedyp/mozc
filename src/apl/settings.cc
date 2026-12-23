// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/settings.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>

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

// Reads the file's JSON object into |json|, which becomes null if there is no
// file. This code runs inside other people's applications, so nothing here may
// throw on a bad file.
std::expected<void, std::string> ReadJson(const fs::path& path, Json& json) {
  json = nullptr;
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    std::error_code ec;
    if (!fs::exists(path, ec) && !ec) {
      return {};
    }
    return std::unexpected("cannot open " + ForLog(path));
  }
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  if (in.bad()) {
    return std::unexpected("cannot read " + ForLog(path));
  }
  json = Json::parse(content, /*cb=*/nullptr, /*allow_exceptions=*/false);
  if (!json.is_object()) {  // Also if it is not JSON at all.
    return std::unexpected(ForLog(path) + " is not a valid settings file");
  }
  return {};
}

}  // namespace

LoadedSettings LoadSettings(const fs::path& path) {
  LoadedSettings loaded;
  Json json;
  if (const auto read = ReadJson(path, json); !read.has_value()) {
    loaded.error = read.error();
    return loaded;
  }
  if (json.is_null()) {  // No file.
    return loaded;
  }
  const auto add_wrong_type = [&](const char* key, const char* type) {
    loaded.error += loaded.error.empty() ? ForLog(path) + ": " : ", ";
    loaded.error += std::string("\"") + key + "\" is not " + type;
  };
  for (const auto& [key, field] : kStringSettings) {
    if (const auto it = json.find(key); it != json.end()) {
      if (it->is_string()) {
        loaded.settings.*field = it->get_ref<const std::string&>();
      } else {
        add_wrong_type(key, "a string");
      }
    }
  }
  for (const auto& [key, field] : kBoolSettings) {
    if (const auto it = json.find(key); it != json.end()) {
      if (it->is_boolean()) {
        loaded.settings.*field = it->get<bool>();
      } else {
        add_wrong_type(key, "true or false");
      }
    }
  }
  return loaded;
}

std::expected<void, std::string> SaveSettings(const fs::path& path,
                                              const Settings& settings) {
  Json json;
  if (const auto read = ReadJson(path, json); !read.has_value()) {
    // Replace a broken file rather than refuse to save.
    std::cerr << "Replacing the settings file: " << read.error() << std::endl;
  }
  if (!json.is_object()) {
    json = Json::object();
  }
  for (const auto& [key, field] : kStringSettings) {
    json[key] = settings.*field;
  }
  for (const auto& [key, field] : kBoolSettings) {
    json[key] = settings.*field;
  }
  // Text that is not UTF-8 is replaced: by default dump() throws on it.
  const std::string content =
      json.dump(/*indent=*/2, ' ', /*ensure_ascii=*/false,
                Json::error_handler_t::replace) +
      "\n";

  std::error_code ec;
  const fs::path dir = path.parent_path();
  if (!dir.empty() && !fs::exists(dir, ec)) {
    fs::create_directories(dir, ec);
    if (ec) {
      return std::unexpected("cannot create " + ForLog(dir) + ": " +
                             ec.message());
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
      return std::unexpected("cannot write " + ForLog(tmp));
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.close();
    if (!out) {
      fs::remove(tmp, ec);
      return std::unexpected("cannot write " + ForLog(tmp));
    }
  }
  fs::rename(tmp, path, ec);
  if (ec) {
    const std::string reason = ec.message();
    fs::remove(tmp, ec);
    return std::unexpected("cannot replace " + ForLog(path) + ": " + reason);
  }
  return {};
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

  LoadedSettings loaded = LoadSettings(path_);
  if (!loaded.error.empty()) {
    std::cerr << "Using defaults for the APL settings that cannot be read: "
              << loaded.error << std::endl;
  }
  error_ = std::move(loaded.error);
  if (loaded.settings == settings_) {
    return false;
  }
  settings_ = std::move(loaded.settings);
  return true;
}

}  // namespace apl
}  // namespace mozc
