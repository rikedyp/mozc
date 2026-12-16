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

// clang-format off
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
// clang-format on

#include <filesystem>
#include <string>
#include <system_error>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "apl/settings.h"

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

constexpr DWORD kReadAccess = FILE_GENERIC_READ | FILE_GENERIC_EXECUTE;

std::string ForMessage(const std::filesystem::path& path) {
  const std::u8string utf8 = path.u8string();
  return std::string(utf8.begin(), utf8.end());
}

// The well-known SID S-1-15-2-1.
struct AllPackagesSid {
  AllPackagesSid() {
    DWORD size = sizeof(buffer);
    ok = ::CreateWellKnownSid(WinBuiltinAnyPackageSid, nullptr, buffer, &size);
  }
  PSID get() { return buffer; }
  BYTE buffer[SECURITY_MAX_SID_SIZE] = {};
  BOOL ok = FALSE;
};

// Returns true if |dacl| has an allow entry for |sid| with all of |access|,
// and, if |inheritable|, inherited by files.
bool HasEntry(PACL dacl, PSID sid, DWORD access, bool inheritable) {
  if (dacl == nullptr) {
    return true;  // A null DACL grants everyone everything.
  }
  for (DWORD i = 0; i < dacl->AceCount; ++i) {
    void* ace = nullptr;
    if (!::GetAce(dacl, i, &ace)) {
      continue;
    }
    const auto* header = static_cast<ACE_HEADER*>(ace);
    if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
      continue;
    }
    const auto* allowed = static_cast<ACCESS_ALLOWED_ACE*>(ace);
    if (!::EqualSid(const_cast<DWORD*>(&allowed->SidStart), sid)) {
      continue;
    }
    if (inheritable && (header->AceFlags & OBJECT_INHERIT_ACE) == 0) {
      continue;
    }
    if (!inheritable && (header->AceFlags & INHERIT_ONLY_ACE) != 0) {
      continue;
    }
    if ((allowed->Mask & access) == access ||
        (allowed->Mask & GENERIC_READ) != 0 ||
        (allowed->Mask & GENERIC_ALL) != 0) {
      return true;
    }
  }
  return false;
}

}  // namespace

absl::Status AllowSandboxedAppsToRead(const std::filesystem::path& directory) {
  std::error_code ec;
  std::filesystem::create_directories(directory, ec);
  if (ec) {
    return absl::UnavailableError(absl::StrCat(
        "cannot create ", ForMessage(directory), ": ", ec.message()));
  }
  AllPackagesSid sid;
  if (!sid.ok) {
    return absl::InternalError("cannot make the ALL APPLICATION PACKAGES SID");
  }
  PACL dacl = nullptr;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  DWORD error = ::GetNamedSecurityInfoW(
      directory.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr,
      nullptr, &dacl, nullptr, &descriptor);
  if (error != ERROR_SUCCESS) {
    return absl::UnavailableError(absl::StrCat(
        "cannot read the access list of ", ForMessage(directory), ": error ",
        error));
  }
  if (HasEntry(dacl, sid.get(), kReadAccess, /*inheritable=*/true)) {
    ::LocalFree(descriptor);
    return absl::OkStatus();
  }
  EXPLICIT_ACCESSW access = {};
  access.grfAccessPermissions = kReadAccess;
  access.grfAccessMode = GRANT_ACCESS;
  access.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
  access.Trustee.TrusteeForm = TRUSTEE_IS_SID;
  access.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
  access.Trustee.ptstrName = static_cast<LPWSTR>(sid.get());
  // Keep the directory's choice of inheriting from its parent or not.
  SECURITY_DESCRIPTOR_CONTROL control = 0;
  DWORD revision = 0;
  const bool is_protected =
      ::GetSecurityDescriptorControl(descriptor, &control, &revision) &&
      (control & SE_DACL_PROTECTED) != 0;
  PACL new_dacl = nullptr;
  error = ::SetEntriesInAclW(1, &access, dacl, &new_dacl);
  ::LocalFree(descriptor);
  if (error != ERROR_SUCCESS) {
    return absl::InternalError(
        absl::StrCat("cannot build an access list: error ", error));
  }
  // Setting the DACL this way also passes the inheritable entry on to the
  // files already in the directory.
  std::wstring name = directory.wstring();
  error = ::SetNamedSecurityInfoW(
      name.data(), SE_FILE_OBJECT,
      DACL_SECURITY_INFORMATION | (is_protected
                                       ? PROTECTED_DACL_SECURITY_INFORMATION
                                       : UNPROTECTED_DACL_SECURITY_INFORMATION),
      nullptr, nullptr, new_dacl, nullptr);
  ::LocalFree(new_dacl);
  if (error != ERROR_SUCCESS) {
    return absl::UnavailableError(absl::StrCat(
        "cannot change the access list of ", ForMessage(directory),
        ": error ", error));
  }
  return absl::OkStatus();
}

bool SandboxedAppsCanRead(const std::filesystem::path& path) {
  AllPackagesSid sid;
  if (!sid.ok) {
    return false;
  }
  PACL dacl = nullptr;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if (::GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT,
                              DACL_SECURITY_INFORMATION, nullptr, nullptr,
                              &dacl, nullptr, &descriptor) != ERROR_SUCCESS) {
    return false;
  }
  const bool result =
      HasEntry(dacl, sid.get(), kReadAccess, /*inheritable=*/false);
  ::LocalFree(descriptor);
  return result;
}

absl::Status SaveSettingsForAllApps(const std::filesystem::path& path,
                                    const apl::Settings& settings) {
  if (absl::Status status = AllowSandboxedAppsToRead(path.parent_path());
      !status.ok()) {
    return status;
  }
  return apl::SaveSettings(path, settings);
}

}  // namespace aplime
}  // namespace win32
}  // namespace mozc
