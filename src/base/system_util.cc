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

#include "base/system_util.h"

#include <string>
#include <utility>

#include "absl/base/no_destructor.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/strings/string_view.h"
#include "absl/synchronization/mutex.h"
#include "base/const.h"
#include "base/environ.h"
#include "base/file_util.h"

#ifdef __APPLE__
#include "base/mac/user_directories.h"
#endif  // __APPLE__

#ifdef _WIN32
#include <optional>

#include "base/win32/win_util.h"

// <windows.h> defines CreateDirectory as CreateDirectoryW.
#undef CreateDirectory
#endif  // _WIN32

#ifdef __linux__
#include <pwd.h>
#include <unistd.h>

#include <cstring>
#endif  // __linux__

namespace mozc {
namespace {

#ifdef __linux__
// MOZC_PROFILE_DIR_NAME is LINUX_MOZC_PROFILE_DIR_NAME in config.bzl.
constexpr char kHomeProfileDirName[] = "." MOZC_PROFILE_DIR_NAME;
constexpr char kProfileDirName[] = MOZC_PROFILE_DIR_NAME;
constexpr char kDefaultProfileDir[] = ".config/" MOZC_PROFILE_DIR_NAME;
#endif  // __linux__

class UserProfileDirectoryImpl final {
 public:
  static UserProfileDirectoryImpl *GetInstance() {
    static absl::NoDestructor<UserProfileDirectoryImpl> impl;
    return impl.get();
  }

  std::string GetDir();
  void SetDir(const std::string& dir);
  std::string ExchangeDir(absl::string_view dir);

 private:
  friend class absl::NoDestructor<UserProfileDirectoryImpl>;

  UserProfileDirectoryImpl() = default;
  ~UserProfileDirectoryImpl() = default;

  std::string GetUserProfileDirectory() const;

  std::string dir_;
  absl::Mutex mutex_;
};

std::string UserProfileDirectoryImpl::GetDir() {
  absl::MutexLock l(mutex_);
  if (!dir_.empty()) {
    return dir_;
  }
  const std::string dir = GetUserProfileDirectory();
  if (absl::Status s = FileUtil::CreateDirectory(dir);
      !s.ok() && !absl::IsAlreadyExists(s)) {
    LOG(ERROR) << "Failed to create directory: " << dir << ": " << s;
  }
  if (absl::Status s = FileUtil::DirectoryExists(dir); !s.ok()) {
    LOG(ERROR) << "User profile directory doesn't exist: " << dir << ": " << s;
  }

  dir_ = dir;
  return dir_;
}

void UserProfileDirectoryImpl::SetDir(const std::string& dir) {
  absl::MutexLock l(mutex_);
  dir_ = dir;
}

std::string UserProfileDirectoryImpl::ExchangeDir(absl::string_view dir) {
  absl::MutexLock l(mutex_);
  return std::exchange(dir_, std::string(dir));
}

std::string UserProfileDirectoryImpl::GetUserProfileDirectory() const {
#if defined(_WIN32)
  const std::optional<std::string>& local_app_data =
      WinUtil::GetLocalAppDataPath();
  DCHECK(local_app_data.has_value());
  return FileUtil::JoinPath(local_app_data.value_or(""), kProductNameInEnglish);

#elif defined(__APPLE__)
  // MOZC_PROFILE_DIR_NAME is APLIME_MACOS_PROFILE_DIR_NAME in config.bzl.
  return FileUtil::JoinPath(mac::GetApplicationSupportDirectory(),
                            MOZC_PROFILE_DIR_NAME);

#elif defined(__linux__)
  // 1. If "$HOME/.<name>" exists, use it.
  // 2. If $XDG_CONFIG_HOME is defined, use "$XDG_CONFIG_HOME/<name>".
  // 3. Otherwise, use "$HOME/.config/<name>".
  // https://specifications.freedesktop.org/basedir-spec/basedir-spec-latest.html
  const std::string home = Environ::GetEnv("HOME");
  if (home.empty()) {
    char buf[1024];
    struct passwd pw, *ppw;
    const uid_t uid = geteuid();
    CHECK_EQ(0, getpwuid_r(uid, &pw, buf, sizeof(buf), &ppw))
        << "Can't get passwd entry for uid " << uid << ".";
    CHECK_LT(0, strlen(pw.pw_dir))
        << "Home directory for uid " << uid << " is not set.";
    return FileUtil::JoinPath(pw.pw_dir, kHomeProfileDirName);
  }

  std::string home_dir = FileUtil::JoinPath(home, kHomeProfileDirName);
  if (FileUtil::DirectoryExists(home_dir).ok()) {
    return home_dir;
  }

  const std::string xdg_config_home = Environ::GetEnv("XDG_CONFIG_HOME");
  if (!xdg_config_home.empty()) {
    return FileUtil::JoinPath(xdg_config_home, kProfileDirName);
  }
  return FileUtil::JoinPath(home, kDefaultProfileDir);

#else
#error Undefined target platform.
#endif  // Platforms
}

}  // namespace

std::string SystemUtil::GetUserProfileDirectory() {
  return UserProfileDirectoryImpl::GetInstance()->GetDir();
}

std::string SystemUtil::GetLoggingDirectory() {
#ifdef __APPLE__
  const std::string dir =
      FileUtil::JoinPath(mac::GetLogsDirectory(), kProductNameInEnglish);
  if (absl::Status s = FileUtil::CreateDirectory(dir); !s.ok()) {
    LOG(ERROR) << s;
  }
  return dir;
#else   // __APPLE__
  return GetUserProfileDirectory();
#endif  // __APPLE__
}

void SystemUtil::SetUserProfileDirectory(const std::string& path) {
  UserProfileDirectoryImpl::GetInstance()->SetDir(path);
}

std::string SystemUtil::ExchangeUserProfileDirectoryForTesting(
    absl::string_view path) {
  return UserProfileDirectoryImpl::GetInstance()->ExchangeDir(path);
}

#ifdef _WIN32
const wchar_t* SystemUtil::GetSystemDir() {
  const std::optional<std::wstring>& dir = WinUtil::GetSystem32Path();
  DCHECK(dir.has_value());
  return dir.has_value() ? dir->c_str() : nullptr;
}
#endif  // _WIN32

}  // namespace mozc
