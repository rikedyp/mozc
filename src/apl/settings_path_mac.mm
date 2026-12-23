// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#import <Foundation/Foundation.h>

#include <filesystem>

#include "apl/settings_path.h"

#ifndef APLIME_PROFILE_DIR_NAME
#error "APLIME_PROFILE_DIR_NAME is set in apl/BUILD.bazel"
#endif  // APLIME_PROFILE_DIR_NAME

namespace mozc {
namespace apl {

std::filesystem::path DefaultSettingsPath() {
  @autoreleasepool {
    NSArray<NSString *> *directories = NSSearchPathForDirectoriesInDomains(
        NSApplicationSupportDirectory, NSUserDomainMask, YES);
    if (directories.count == 0) {
      return std::filesystem::path();
    }
    // APLIME_MACOS_PROFILE_DIR_NAME in config.bzl.
    return std::filesystem::path(directories[0].fileSystemRepresentation) /
           APLIME_PROFILE_DIR_NAME / kSettingsFileName;
  }
}

}  // namespace apl
}  // namespace mozc
