// Spike C for Windows: registers or unregisters apl_tip64.dll as a TSF text
// service. Throwaway; a real build would do this from the installer.
//
//   apl_tip_register register <absolute path of apl_tip64.dll> [hkl-hex]
//   apl_tip_register unregister
//
// |hkl-hex| is the optional substitute keyboard layout of the profile
// (ITfInputProcessorProfileMgr::RegisterProfile hklSubstitute).

#include <windows.h>

#include <msctf.h>
#include <objbase.h>

#include <cstdio>
#include <cwchar>
#include <string>

#include "win32/base/tsf_profile.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

namespace {

using ::mozc::win32::TsfProfile;

constexpr wchar_t kDescription[] = L"APL IME (spike C)";

// A keyboard that needs no COM registration lookup (works in AppContainer
// processes) and shows in the Windows 8+ input switcher.
const GUID kCategories[] = {
    GUID_TFCAT_TIP_KEYBOARD,
    GUID_TFCAT_TIPCAP_COMLESS,
    GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
};

std::wstring ClsidKey() {
  wchar_t guid[64] = {};
  ::StringFromGUID2(TsfProfile::GetTextServiceGuid(), guid, 64);
  return std::wstring(L"CLSID\\") + guid;
}

HRESULT Register(const wchar_t* dll_path, HKL substitute) {
  const std::wstring key_path = ClsidKey() + L"\\InProcServer32";
  HKEY key = nullptr;
  LONG err = ::RegCreateKeyExW(HKEY_CLASSES_ROOT, key_path.c_str(), 0, nullptr,
                               0, KEY_WRITE | KEY_WOW64_64KEY, nullptr, &key,
                               nullptr);
  if (err != ERROR_SUCCESS) {
    return HRESULT_FROM_WIN32(err);
  }
  ::RegSetValueExW(key, nullptr, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(dll_path),
                   static_cast<DWORD>((wcslen(dll_path) + 1) * sizeof(wchar_t)));
  constexpr wchar_t kModel[] = L"Apartment";
  ::RegSetValueExW(key, L"ThreadingModel", 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(kModel), sizeof(kModel));
  ::RegCloseKey(key);

  ITfInputProcessorProfileMgr* mgr = nullptr;
  HRESULT hr = ::CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr,
                                  reinterpret_cast<void**>(&mgr));
  if (FAILED(hr)) {
    return hr;
  }
  hr = mgr->RegisterProfile(
      TsfProfile::GetTextServiceGuid(), TsfProfile::GetLangId(),
      TsfProfile::GetProfileGuid(), kDescription,
      static_cast<ULONG>(wcslen(kDescription)), dll_path,
      static_cast<ULONG>(wcslen(dll_path)), 0, substitute, 0, TRUE, 0);
  mgr->Release();
  if (FAILED(hr)) {
    return hr;
  }

  ITfCategoryMgr* category = nullptr;
  hr = ::CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                          IID_ITfCategoryMgr,
                          reinterpret_cast<void**>(&category));
  if (FAILED(hr)) {
    return hr;
  }
  for (const GUID& guid : kCategories) {
    hr = category->RegisterCategory(TsfProfile::GetTextServiceGuid(), guid,
                                    TsfProfile::GetTextServiceGuid());
    if (FAILED(hr)) {
      break;
    }
  }
  category->Release();
  return hr;
}

HRESULT Unregister() {
  ITfCategoryMgr* category = nullptr;
  if (SUCCEEDED(::CoCreateInstance(CLSID_TF_CategoryMgr, nullptr,
                                   CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr,
                                   reinterpret_cast<void**>(&category)))) {
    for (const GUID& guid : kCategories) {
      category->UnregisterCategory(TsfProfile::GetTextServiceGuid(), guid,
                                   TsfProfile::GetTextServiceGuid());
    }
    category->Release();
  }
  ITfInputProcessorProfileMgr* mgr = nullptr;
  HRESULT hr = ::CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr,
                                  reinterpret_cast<void**>(&mgr));
  if (SUCCEEDED(hr)) {
    hr = mgr->UnregisterProfile(TsfProfile::GetTextServiceGuid(),
                                TsfProfile::GetLangId(),
                                TsfProfile::GetProfileGuid(), 0);
    mgr->Release();
  }
  ITfInputProcessorProfiles* profiles = nullptr;
  if (SUCCEEDED(::CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                   CLSCTX_INPROC_SERVER,
                                   IID_ITfInputProcessorProfiles,
                                   reinterpret_cast<void**>(&profiles)))) {
    profiles->Unregister(TsfProfile::GetTextServiceGuid());
    profiles->Release();
  }
  ::RegDeleteTreeW(HKEY_CLASSES_ROOT, ClsidKey().c_str());
  return hr;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (FAILED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
    return 2;
  }
  HRESULT hr = E_INVALIDARG;
  if (argc >= 3 && wcscmp(argv[1], L"register") == 0) {
    HKL substitute = nullptr;
    if (argc >= 4) {
      substitute = reinterpret_cast<HKL>(
          static_cast<ULONG_PTR>(wcstoul(argv[3], nullptr, 16)));
    }
    hr = Register(argv[2], substitute);
  } else if (argc >= 2 && wcscmp(argv[1], L"unregister") == 0) {
    hr = Unregister();
  } else {
    fwprintf(stderr,
             L"usage: apl_tip_register register <dll> [hkl-hex] | unregister\n");
  }
  wprintf(L"hr=0x%08lx\n", static_cast<unsigned long>(hr));
  ::CoUninitialize();
  return SUCCEEDED(hr) ? 0 : 1;
}
