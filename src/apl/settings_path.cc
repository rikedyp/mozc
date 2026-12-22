// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "apl/settings_path.h"

#include <filesystem>
#include <string>

#include "base/system_util.h"

namespace mozc {
namespace apl {

std::filesystem::path DefaultSettingsPath() {
  const std::string dir = SystemUtil::GetUserProfileDirectory();
  return std::filesystem::path(std::u8string(dir.begin(), dir.end())) /
         "settings.json";
}

}  // namespace apl
}  // namespace mozc
