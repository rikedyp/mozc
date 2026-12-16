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


#include "win32/aplime/settings_acl.h"

#include <windows.h>
#include <aclapi.h>
#include <sddl.h>

#include <filesystem>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "apl/settings.h"
#include "testing/gunit.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

namespace fs = std::filesystem;

class SettingsAclTest : public ::testing::Test {
 protected:
  void SetUp() override {
    wchar_t temp[MAX_PATH] = {};
    ASSERT_NE(::GetTempPathW(MAX_PATH, temp), 0);
    dir_ = fs::path(temp) /
           (L"aplime_settings_acl_test_" +
            std::to_wstring(::GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(dir_, ec);
  }
  void TearDown() override {
    std::error_code ec;
    fs::remove_all(dir_, ec);
  }
  fs::path dir_;
};

TEST_F(SettingsAclTest, PlainSaveIsNotReadableBySandboxedApps) {
  // The temporary directory does not grant ALL APPLICATION PACKAGES
  // anything, so this shows that the test below tests something.
  const fs::path file = dir_ / "plain" / "config1.db";
  ASSERT_TRUE(apl::SaveSettings(file, apl::Settings()).ok());
  EXPECT_FALSE(SandboxedAppsCanRead(file));
}

TEST_F(SettingsAclTest, ReadableAfterEverySave) {
  const fs::path file = dir_ / "settings" / "config1.db";
  apl::Settings settings;
  ASSERT_TRUE(SaveSettingsForAllApps(file, settings).ok());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
  EXPECT_TRUE(SandboxedAppsCanRead(file.parent_path()));

  // SaveSettings replaces the file; the new one still grants read.
  settings.shift_right_alt = true;
  ASSERT_TRUE(apl::SaveSettings(file, settings).ok());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
  settings.shift_left_ctrl = true;
  ASSERT_TRUE(SaveSettingsForAllApps(file, settings).ok());
  EXPECT_TRUE(SandboxedAppsCanRead(file));

  const absl::StatusOr<apl::Settings> loaded = apl::LoadSettings(file);
  ASSERT_TRUE(loaded.ok());
  EXPECT_EQ(*loaded, settings);
}

TEST_F(SettingsAclTest, ExistingFileGetsTheEntry) {
  // A file saved before the directory was fixed (e.g. by an older version).
  const fs::path file = dir_ / "old" / "config1.db";
  ASSERT_TRUE(apl::SaveSettings(file, apl::Settings()).ok());
  ASSERT_FALSE(SandboxedAppsCanRead(file));
  ASSERT_TRUE(AllowSandboxedAppsToRead(file.parent_path()).ok());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
  // A second call changes nothing and succeeds.
  EXPECT_TRUE(AllowSandboxedAppsToRead(file.parent_path()).ok());
}

// Returns the directory's DACL in SDDL, with "P" first if it is protected
// (does not inherit from its parent).
std::wstring DaclString(const fs::path& path) {
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if (::GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT,
                              DACL_SECURITY_INFORMATION, nullptr, nullptr,
                              nullptr, nullptr,
                              &descriptor) != ERROR_SUCCESS) {
    return L"";
  }
  wchar_t* sddl = nullptr;
  std::wstring result;
  if (::ConvertSecurityDescriptorToStringSecurityDescriptorW(
          descriptor, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &sddl,
          nullptr)) {
    result = sddl;
    ::LocalFree(sddl);
  }
  ::LocalFree(descriptor);
  return result;
}

TEST_F(SettingsAclTest, KeepsAProtectedDirectoryAsItWas) {
  // Mozc's own code made the settings directory with its own entries that
  // do not inherit from the parent. Adding ours must keep them.
  const fs::path dir = dir_ / "protected";
  ASSERT_TRUE(fs::create_directories(dir));
  // Protected: SYSTEM, Administrators and the owner, full control.
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  ASSERT_TRUE(::ConvertStringSecurityDescriptorToSecurityDescriptorW(
      L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FA;;;OW)", SDDL_REVISION_1,
      &descriptor, nullptr));
  BOOL present = FALSE, defaulted = FALSE;
  PACL dacl = nullptr;
  ASSERT_TRUE(
      ::GetSecurityDescriptorDacl(descriptor, &present, &dacl, &defaulted));
  std::wstring name = dir.wstring();
  ASSERT_EQ(::SetNamedSecurityInfoW(
                name.data(), SE_FILE_OBJECT,
                DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                nullptr, nullptr, dacl, nullptr),
            ERROR_SUCCESS);
  ::LocalFree(descriptor);
  const std::wstring before = DaclString(dir);
  ASSERT_TRUE(before.starts_with(L"D:P")) << before;

  ASSERT_TRUE(AllowSandboxedAppsToRead(dir).ok());
  const std::wstring after = DaclString(dir);
  EXPECT_TRUE(after.starts_with(L"D:P")) << after;
  // Every entry it had is still there.
  for (size_t start = before.find(L'('); start != std::wstring::npos;
       start = before.find(L'(', start + 1)) {
    const std::wstring entry =
        before.substr(start, before.find(L')', start) - start + 1);
    EXPECT_NE(after.find(entry), std::wstring::npos) << entry << " " << after;
  }
  const fs::path file = dir / "config1.db";
  ASSERT_TRUE(apl::SaveSettings(file, apl::Settings()).ok());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
}

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc
