// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


#include "win32/aplime/settings_acl.h"

#include <windows.h>
#include <aclapi.h>
#include <sddl.h>

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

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
  const fs::path file = dir_ / "plain" / "settings.json";
  ASSERT_TRUE(apl::SaveSettings(file, apl::Settings()).has_value());
  EXPECT_FALSE(SandboxedAppsCanRead(file));
}

TEST_F(SettingsAclTest, ReadableAfterEverySave) {
  const fs::path file = dir_ / "settings" / "settings.json";
  apl::Settings settings;
  ASSERT_TRUE(SaveSettingsForAllApps(file, settings).has_value());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
  EXPECT_TRUE(SandboxedAppsCanRead(file.parent_path()));

  // SaveSettings replaces the file; the new one still grants read.
  settings.shift_right_alt = true;
  ASSERT_TRUE(apl::SaveSettings(file, settings).has_value());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
  settings.shift_left_ctrl = true;
  ASSERT_TRUE(SaveSettingsForAllApps(file, settings).has_value());
  EXPECT_TRUE(SandboxedAppsCanRead(file));

  const std::expected<apl::Settings, std::string> loaded =
      apl::LoadSettings(file);
  ASSERT_TRUE(loaded.has_value());
  EXPECT_EQ(*loaded, settings);
}

TEST_F(SettingsAclTest, ExistingFileGetsTheEntry) {
  // A file saved before the directory was fixed (e.g. by an older version).
  const fs::path file = dir_ / "old" / "settings.json";
  ASSERT_TRUE(apl::SaveSettings(file, apl::Settings()).has_value());
  ASSERT_FALSE(SandboxedAppsCanRead(file));
  ASSERT_TRUE(AllowSandboxedAppsToRead(file.parent_path()).has_value());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
  // A second call changes nothing and succeeds.
  EXPECT_TRUE(AllowSandboxedAppsToRead(file.parent_path()).has_value());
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
  // A settings directory whose entries do not inherit from the parent. Adding
  // the sandbox entries must keep them.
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

  ASSERT_TRUE(AllowSandboxedAppsToRead(dir).has_value());
  const std::wstring after = DaclString(dir);
  EXPECT_TRUE(after.starts_with(L"D:P")) << after;
  // Every entry it had is still there.
  for (size_t start = before.find(L'('); start != std::wstring::npos;
       start = before.find(L'(', start + 1)) {
    const std::wstring entry =
        before.substr(start, before.find(L')', start) - start + 1);
    EXPECT_NE(after.find(entry), std::wstring::npos) << entry << " " << after;
  }
  const fs::path file = dir / "settings.json";
  ASSERT_TRUE(apl::SaveSettings(file, apl::Settings()).has_value());
  EXPECT_TRUE(SandboxedAppsCanRead(file));
}

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc
