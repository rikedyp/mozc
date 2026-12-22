// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


// Registers the APL IME text service. The installer runs it; it is also
// handy for testing. Run as administrator:
//
//   aplime_register register <aplime_tip64.dll> [<aplime_tip32.dll>]
//   aplime_register unregister
//   aplime_register list     (any user: the session's keyboards and IMEs)
//   aplime_register activate <langid in hex>  (any user: switch the whole
//                            session to the APL IME under that language)
//
// It registers, through TsfRegistrar: the COM server (the 64-bit DLL in the
// 64-bit registry view and, if given, the 32-bit DLL in the 32-bit view, for
// 32-bit apps), one profile per supported language (register only: it never
// adds the IME to anyone's keyboard list), and the TSF categories.

// clang-format off
#include <windows.h>
#include <msctf.h>
#include <objbase.h>
// clang-format on

#include <cstdio>
#include <cwchar>
#include <string>

#include "win32/base/tsf_profile.h"
#include "win32/base/tsf_registrar.h"

#pragma comment(lib, "user32.lib")

namespace {

using ::mozc::win32::COMServerBitness;
using ::mozc::win32::TsfRegistrar;

HRESULT Register(const std::wstring& dll_path,
                 const std::wstring& dll32_path) {
  HRESULT hr = TsfRegistrar::RegisterCOMServer(
      dll_path.c_str(), static_cast<DWORD>(dll_path.size()),
      COMServerBitness::k64bit);
  wprintf(L"RegisterCOMServer hr=0x%08lx\n", static_cast<unsigned long>(hr));
  if (FAILED(hr)) {
    return hr;
  }
  if (!dll32_path.empty()) {
    hr = TsfRegistrar::RegisterCOMServer(
        dll32_path.c_str(), static_cast<DWORD>(dll32_path.size()),
        COMServerBitness::k32bit);
    wprintf(L"RegisterCOMServer (32-bit) hr=0x%08lx\n",
            static_cast<unsigned long>(hr));
    if (FAILED(hr)) {
      return hr;
    }
  }
  hr = TsfRegistrar::RegisterProfiles(dll_path);
  wprintf(L"RegisterProfiles hr=0x%08lx\n", static_cast<unsigned long>(hr));
  if (FAILED(hr)) {
    return hr;
  }
  hr = TsfRegistrar::RegisterCategories();
  wprintf(L"RegisterCategories hr=0x%08lx\n", static_cast<unsigned long>(hr));
  return hr;
}

// Prints every keyboard and IME profile TSF knows for this session, with
// whether it is enabled (offered in the language switcher) and active.
HRESULT List() {
  ITfInputProcessorProfileMgr* mgr = nullptr;
  HRESULT hr = ::CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr,
                                  reinterpret_cast<void**>(&mgr));
  if (FAILED(hr)) {
    return hr;
  }
  IEnumTfInputProcessorProfiles* profiles = nullptr;
  hr = mgr->EnumProfiles(0, &profiles);
  if (SUCCEEDED(hr)) {
    TF_INPUTPROCESSORPROFILE profile = {};
    ULONG fetched = 0;
    while (profiles->Next(1, &profile, &fetched) == S_OK && fetched == 1) {
      const bool is_apl_ime = IsEqualCLSID(
          profile.clsid, ::mozc::win32::TsfProfile::GetTextServiceGuid());
      if (profile.dwProfileType == TF_PROFILETYPE_KEYBOARDLAYOUT) {
        wprintf(L"%04x keyboard %08llx", profile.langid,
                static_cast<unsigned long long>(
                    reinterpret_cast<uintptr_t>(profile.hkl)));
      } else if (is_apl_ime) {
        wprintf(L"%04x APL IME", profile.langid);
      } else {
        wchar_t clsid[64] = {};
        ::StringFromGUID2(profile.clsid, clsid, 64);
        wprintf(L"%04x tip %ls", profile.langid, clsid);
      }
      wprintf(L"%ls%ls\n",
              (profile.dwFlags & TF_IPP_FLAG_ENABLED) ? L" enabled" : L"",
              (profile.dwFlags & TF_IPP_FLAG_ACTIVE) ? L" active" : L"");
    }
    profiles->Release();
  }
  mgr->Release();
  HKL layouts[64] = {};
  const int count = ::GetKeyboardLayoutList(64, layouts);
  wprintf(L"GetKeyboardLayoutList:");
  for (int i = 0; i < count; ++i) {
    wprintf(L" %08llx", static_cast<unsigned long long>(
                            reinterpret_cast<uintptr_t>(layouts[i])));
  }
  wprintf(L"\n");
  return hr;
}

// Switches the session to the APL IME under |langid|, as choosing it in
// Win+Space would.
HRESULT Activate(LANGID langid) {
  ITfInputProcessorProfileMgr* mgr = nullptr;
  HRESULT hr = ::CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr,
                                  reinterpret_cast<void**>(&mgr));
  if (FAILED(hr)) {
    return hr;
  }
  hr = mgr->ActivateProfile(
      TF_PROFILETYPE_INPUTPROCESSOR, langid,
      ::mozc::win32::TsfProfile::GetTextServiceGuid(),
      ::mozc::win32::TsfProfile::GetProfileGuid(), nullptr,
      TF_IPPMF_FORSESSION | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
  mgr->Release();
  wprintf(L"ActivateProfile %04x hr=0x%08lx\n", langid,
          static_cast<unsigned long>(hr));
  return hr;
}

void Unregister() {
  TsfRegistrar::UnregisterCategories();
  TsfRegistrar::UnregisterProfiles();
  TsfRegistrar::UnregisterCOMServer(COMServerBitness::k64bit);
  TsfRegistrar::UnregisterCOMServer(COMServerBitness::k32bit);
}

// Returns the full path of |path|, or an empty string if it has none.
std::wstring FullPath(const wchar_t* path) {
  wchar_t full_path[MAX_PATH] = {};
  if (::GetFullPathNameW(path, MAX_PATH, full_path, nullptr) == 0) {
    return std::wstring();
  }
  return full_path;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (FAILED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
    return 2;
  }
  int result = 1;
  if ((argc == 3 || argc == 4) && wcscmp(argv[1], L"register") == 0) {
    const std::wstring dll_path = FullPath(argv[2]);
    const std::wstring dll32_path = argc == 4 ? FullPath(argv[3]) : L"";
    if (!dll_path.empty() && (argc == 3 || !dll32_path.empty()) &&
        SUCCEEDED(Register(dll_path, dll32_path))) {
      result = 0;
    }
  } else if (argc == 3 && wcscmp(argv[1], L"activate") == 0) {
    const LANGID langid =
        static_cast<LANGID>(wcstoul(argv[2], nullptr, /*base=*/16));
    result = SUCCEEDED(Activate(langid)) ? 0 : 1;
  } else if (argc == 2 && wcscmp(argv[1], L"list") == 0) {
    result = SUCCEEDED(List()) ? 0 : 1;
  } else if (argc == 2 && wcscmp(argv[1], L"unregister") == 0) {
    Unregister();
    result = 0;
  } else {
    fwprintf(stderr,
             L"usage: aplime_register register <aplime_tip64.dll> "
             L"[<aplime_tip32.dll>] | "
             L"unregister | list | activate <langid>\n");
  }
  ::CoUninitialize();
  return result;
}
