// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include <windows.h>
#include <objbase.h>
#include <shlobj.h>

#include <filesystem>
#include <string>

#include "apl/settings_path.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")

namespace mozc {
namespace apl {
namespace {

// The settings program and every application must agree on this name.
constexpr wchar_t kProfileDirName[] = L"APL IME";

bool IsInAppContainer(bool* in_app_container) {
  HANDLE token = nullptr;
  if (!::OpenProcessToken(::GetCurrentProcess(),
                          TOKEN_QUERY | TOKEN_QUERY_SOURCE, &token)) {
    return false;
  }
  DWORD value = 0;
  DWORD size = 0;
  const bool ok = ::GetTokenInformation(token, TokenIsAppContainer, &value,
                                        sizeof(value), &size) &&
                  size == sizeof(value);
  ::CloseHandle(token);
  *in_app_container = value != 0;
  return ok;
}

// In an AppContainer (e.g. a Store app), local application data is
// "%LOCALAPPDATA%\Packages\<package>\...", so take the part before that. This
// is not documented. The person's real LocalLow folder is next to it.
bool GetLocalLowFromAppContainer(std::wstring* dir) {
  wchar_t buffer[MAX_PATH] = {};
  if (FAILED(::SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr,
                                SHGFP_TYPE_CURRENT, buffer))) {
    return false;
  }
  const std::wstring path = buffer;
  const size_t packages = path.find(L"\\Packages\\");
  if (packages == std::wstring::npos || packages == 0) {
    return false;
  }
  *dir = path.substr(0, packages) + L"Low";
  return true;
}

bool GetLocalLow(std::wstring* dir) {
  bool in_app_container = false;
  if (!IsInAppContainer(&in_app_container)) {
    return false;
  }
  if (in_app_container) {
    return GetLocalLowFromAppContainer(dir);
  }
  wchar_t* buffer = nullptr;
  const HRESULT result =
      ::SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr, &buffer);
  if (SUCCEEDED(result) && buffer != nullptr) {
    *dir = buffer;
  }
  ::CoTaskMemFree(buffer);
  return !dir->empty();
}

// The shell API has been seen to raise an exception in some applications
// (Mozc's b/5707813), which must not take the application down. A function
// with __try cannot have objects with destructors.
bool SafeGetLocalLow(std::wstring* dir) {
  __try {
    return GetLocalLow(dir);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

}  // namespace

std::filesystem::path DefaultSettingsPath() {
  std::wstring dir;
  if (!SafeGetLocalLow(&dir)) {
    return std::filesystem::path();
  }
  return std::filesystem::path(dir) / kProfileDirName / kSettingsFileName;
}

}  // namespace apl
}  // namespace mozc
