// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "base/mac/user_directories.h"

#import <Foundation/Foundation.h>

#include <string>

namespace mozc {
namespace mac {
namespace {

NSString *UserDirectory(NSSearchPathDirectory directory) {
  return NSSearchPathForDirectoriesInDomains(directory, NSUserDomainMask, YES).firstObject;
}

std::string ToPath(NSString *path) {
  return path.length > 0 ? std::string(path.fileSystemRepresentation) : std::string();
}

}  // namespace

std::string GetApplicationSupportDirectory() {
  @autoreleasepool {
    return ToPath(UserDirectory(NSApplicationSupportDirectory));
  }
}

std::string GetLogsDirectory() {
  @autoreleasepool {
    return ToPath([UserDirectory(NSLibraryDirectory) stringByAppendingPathComponent:@"Logs"]);
  }
}

}  // namespace mac
}  // namespace mozc
