// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include <pwd.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include "apl/settings_path.h"

#ifndef APLIME_PROFILE_DIR_NAME
#error "APLIME_PROFILE_DIR_NAME is set in apl/BUILD.bazel"
#endif  // APLIME_PROFILE_DIR_NAME

namespace mozc {
namespace apl {
namespace {

namespace fs = std::filesystem;

// LINUX_MOZC_PROFILE_DIR_NAME in config.bzl.
constexpr std::string_view kProfileDirName = APLIME_PROFILE_DIR_NAME;

// An environment variable, or "" if it is not set.
std::string GetEnv(const char* name) {
  const char* value = std::getenv(name);
  return value != nullptr ? value : "";
}

// The first of these that applies:
//   ~/.aplime, if it exists or if $HOME is not set
//   $XDG_CONFIG_HOME/aplime, if $XDG_CONFIG_HOME is set
//   ~/.config/aplime
// https://specifications.freedesktop.org/basedir-spec/latest/
fs::path ProfileDirectory() {
  const std::string dot_name = "." + std::string(kProfileDirName);
  const std::string home = GetEnv("HOME");
  if (home.empty()) {
    // Not getpwuid(), which is not safe once other threads run.
    struct passwd user;
    struct passwd* found = nullptr;
    char buffer[16 * 1024];
    if (::getpwuid_r(::geteuid(), &user, buffer, sizeof(buffer), &found) != 0 ||
        found == nullptr || user.pw_dir == nullptr || *user.pw_dir == '\0') {
      return fs::path();
    }
    return fs::path(user.pw_dir) / dot_name;
  }
  std::error_code ec;
  if (const fs::path dir = fs::path(home) / dot_name;
      fs::is_directory(dir, ec)) {
    return dir;
  }
  if (const std::string config = GetEnv("XDG_CONFIG_HOME"); !config.empty()) {
    return fs::path(config) / kProfileDirName;
  }
  return fs::path(home) / ".config" / kProfileDirName;
}

}  // namespace

fs::path DefaultSettingsPath() {
  const fs::path dir = ProfileDirectory();
  return dir.empty() ? fs::path() : dir / kSettingsFileName;
}

}  // namespace apl
}  // namespace mozc
