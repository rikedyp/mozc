// Copyright 2010-2021, Google Inc.
// Copyright 2026, Dyalog Ltd.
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

#ifndef MOZC_BASE_SYSTEM_UTIL_H_
#define MOZC_BASE_SYSTEM_UTIL_H_

#include <string>

#include "absl/strings/string_view.h"

namespace mozc {

// Per-user and system directories.
class SystemUtil {
 public:
  SystemUtil() = delete;
  SystemUtil(const SystemUtil&) = delete;
  SystemUtil& operator=(const SystemUtil&) = delete;

  // Returns the directory that holds the user's settings, and creates it if
  // needed:
  // - Linux: "$XDG_CONFIG_HOME/aplime", or "~/.config/aplime" if that is not
  //   set. "~/.aplime" is used instead if it exists.
  // - macOS: "~/Library/Application Support/AplIme".
  // - Windows: "%USERPROFILE%\\AppData\\LocalLow\\APL IME".
  static std::string GetUserProfileDirectory();

  // Returns the directory for log files: "~/Library/Logs/APL IME" on macOS, the
  // user profile directory elsewhere.
  static std::string GetLoggingDirectory();

  // Overrides the user profile directory. An empty |path| restores the
  // default.
  static void SetUserProfileDirectory(const std::string& path);

  // Atomically replaces the cached user profile directory and returns the
  // previous override (or empty string if unset), without initializing the
  // default user profile directory on disk.
  static std::string ExchangeUserProfileDirectoryForTesting(
      absl::string_view path);

#ifdef _WIN32
  // Returns the Windows system directory, or nullptr on failure. The caller
  // does not own the pointer. Thread safe.
  static const wchar_t* GetSystemDir();
#endif  // _WIN32
};

}  // namespace mozc

#endif  // MOZC_BASE_SYSTEM_UTIL_H_
