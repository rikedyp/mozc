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


#include "win32/aplime/windows_keyboard.h"

// clang-format off
#include <windows.h>
#include <msctf.h>
#include <objbase.h>
// clang-format on

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "base/win32/wide_char.h"
#include "win32/aplime/layout_check.h"
#include "win32/base/tsf_profile.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

// The keyboard layout DLL tables (kbd.h in the Windows Driver Kit), as far
// as they are read here. A 64-bit process loads the 64-bit DLLs in System32,
// whose pointers are native.
struct KbdVkToBit {
  BYTE vk;
  BYTE mod_bits;
};
struct KbdModifiers {
  KbdVkToBit* vk_to_bit;
  WORD max_mod_bits;
  BYTE mod_number[1];  // Really max_mod_bits + 1 entries.
};
struct KbdVkToWcharTable {
  BYTE* rows;  // Rows of {BYTE vk; BYTE attributes; WCHAR wch[n];}.
  BYTE modifications;  // n.
  BYTE row_size;
};
struct KbdVscVk {
  BYTE vsc;
  USHORT vk;
};
struct KbdTables {
  KbdModifiers* char_modifiers;
  KbdVkToWcharTable* vk_to_wchar_tables;
  void* dead_keys;
  void* key_names;
  void* key_names_ext;
  void* key_names_dead;
  USHORT* vsc_to_vk;
  BYTE max_vsc_to_vk;
  KbdVscVk* vsc_to_vk_e0;
  KbdVscVk* vsc_to_vk_e1;
  DWORD locale_flags;
};

constexpr BYTE kKbdShift = 0x01;
constexpr BYTE kKbdCtrl = 0x02;
constexpr BYTE kKbdAlt = 0x04;
constexpr BYTE kShiftInvalid = 0x0F;
constexpr DWORD kLocaleFlagAltGr = 0x0001;  // KLLF_ALTGR
constexpr WCHAR kWchNone = 0xF000;
constexpr WCHAR kWchDead = 0xF001;
constexpr WCHAR kWchLigature = 0xF002;
constexpr BYTE kVkDeadRow = 0xFF;

// The scan codes of the main block, where the APL glyphs are.
constexpr uint16_t kMainBlockScanCodes[] = {
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
    0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29,
    0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x56,
};

std::wstring GuidString(REFGUID guid) {
  wchar_t text[64] = {};
  ::StringFromGUID2(guid, text, 64);
  return text;
}

std::wstring RegString(HKEY root, const wchar_t* key, const wchar_t* name) {
  wchar_t value[512] = {};
  DWORD size = sizeof(value);
  if (::RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, value, &size) !=
      ERROR_SUCCESS) {
    return std::wstring();
  }
  return value;
}

std::vector<std::wstring> RegMultiString(HKEY root, const wchar_t* key,
                                         const wchar_t* name) {
  DWORD size = 0;
  if (::RegGetValueW(root, key, name, RRF_RT_REG_MULTI_SZ, nullptr, nullptr,
                     &size) != ERROR_SUCCESS) {
    return {};
  }
  std::vector<wchar_t> buffer(size / sizeof(wchar_t) + 2, L'\0');
  if (::RegGetValueW(root, key, name, RRF_RT_REG_MULTI_SZ, nullptr,
                     buffer.data(), &size) != ERROR_SUCCESS) {
    return {};
  }
  std::vector<std::wstring> result;
  for (const wchar_t* p = buffer.data(); *p != L'\0'; p += wcslen(p) + 1) {
    result.emplace_back(p);
  }
  return result;
}

// Reads one language of HKCU\Control Panel\International\User Profile. Its
// values are named "<langid>:<KLID>" for keyboards and
// "<langid>:{clsid}{profile}" for text services.
LanguageEntry ReadLanguage(const std::wstring& tag) {
  LanguageEntry language;
  language.tag = WideToUtf8(tag);
  wchar_t name[LOCALE_NAME_MAX_LENGTH * 4] = {};
  if (::GetLocaleInfoEx(tag.c_str(), LOCALE_SENGLISHDISPLAYNAME, name,
                        static_cast<int>(std::size(name))) > 0) {
    language.display_name = WideToUtf8(name);
  }
  language.langid = LANGIDFROMLCID(::LocaleNameToLCID(tag.c_str(), 0));
  const std::wstring ime =
      GuidString(TsfProfile::GetTextServiceGuid()) +
      GuidString(TsfProfile::GetProfileGuid());

  const std::wstring key =
      L"Control Panel\\International\\User Profile\\" + tag;
  HKEY handle = nullptr;
  if (::RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, KEY_READ, &handle) !=
      ERROR_SUCCESS) {
    return language;
  }
  for (DWORD i = 0;; ++i) {
    wchar_t value_name[256] = {};
    DWORD value_name_size = static_cast<DWORD>(std::size(value_name));
    if (::RegEnumValueW(handle, i, value_name, &value_name_size, nullptr,
                        nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
      break;
    }
    const std::wstring_view entry(value_name, value_name_size);
    if (entry.size() < 6 || entry[4] != L':') {
      continue;
    }
    const uint16_t langid = static_cast<uint16_t>(
        wcstoul(std::wstring(entry.substr(0, 4)).c_str(), nullptr, 16));
    if (langid != 0) {
      language.langid = langid;
    }
    const std::wstring_view rest = entry.substr(5);
    if (rest.front() == L'{') {
      if (_wcsicmp(std::wstring(rest).c_str(), ime.c_str()) == 0) {
        language.ime_listed = true;
      }
    } else if (rest.size() == 8) {
      language.keyboards.push_back(static_cast<uint32_t>(
          wcstoul(std::wstring(rest).c_str(), nullptr, 16)));
    }
  }
  ::RegCloseKey(handle);
  return language;
}

std::vector<uint16_t> ReadRegisteredLanguages() {
  const std::wstring key = L"SOFTWARE\\Microsoft\\CTF\\TIP\\" +
                           GuidString(TsfProfile::GetTextServiceGuid()) +
                           L"\\LanguageProfile";
  const std::wstring profile = GuidString(TsfProfile::GetProfileGuid());
  std::vector<uint16_t> result;
  HKEY handle = nullptr;
  if (::RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0,
                      KEY_READ | KEY_WOW64_64KEY, &handle) != ERROR_SUCCESS) {
    return result;
  }
  for (DWORD i = 0;; ++i) {
    wchar_t sub[64] = {};
    DWORD sub_size = static_cast<DWORD>(std::size(sub));
    if (::RegEnumKeyExW(handle, i, sub, &sub_size, nullptr, nullptr, nullptr,
                        nullptr) != ERROR_SUCCESS) {
      break;
    }
    HKEY profile_key = nullptr;
    const std::wstring path = std::wstring(sub) + L"\\" + profile;
    if (::RegOpenKeyExW(handle, path.c_str(), 0, KEY_READ | KEY_WOW64_64KEY,
                        &profile_key) == ERROR_SUCCESS) {
      ::RegCloseKey(profile_key);
      result.push_back(static_cast<uint16_t>(wcstoul(sub, nullptr, 16)));
    }
  }
  ::RegCloseKey(handle);
  return result;
}

ITfInputProcessorProfiles* CreateProfiles() {
  ITfInputProcessorProfiles* profiles = nullptr;
  if (FAILED(::CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_ITfInputProcessorProfiles,
                                reinterpret_cast<void**>(&profiles)))) {
    return nullptr;
  }
  return profiles;
}

}  // namespace

std::wstring ImeProfileString(uint16_t langid) {
  wchar_t prefix[8] = {};
  swprintf_s(prefix, L"%04X:", langid);
  return prefix + GuidString(TsfProfile::GetTextServiceGuid()) +
         GuidString(TsfProfile::GetProfileGuid());
}

KeyboardSetup WindowsKeyboard::ReadSetup() {
  KeyboardSetup setup;
  for (const std::wstring& tag :
       RegMultiString(HKEY_CURRENT_USER,
                      L"Control Panel\\International\\User Profile",
                      L"Languages")) {
    setup.languages.push_back(ReadLanguage(tag));
  }
  setup.registered = ReadRegisteredLanguages();
  if (ITfInputProcessorProfiles* profiles = CreateProfiles()) {
    for (const LanguageEntry& language : setup.languages) {
      if (std::find(setup.registered.begin(), setup.registered.end(),
                    language.langid) == setup.registered.end()) {
        continue;
      }
      BOOL enabled = TRUE;
      if (SUCCEEDED(profiles->IsEnabledLanguageProfile(
              TsfProfile::GetTextServiceGuid(), language.langid,
              TsfProfile::GetProfileGuid(), &enabled)) &&
          !enabled) {
        setup.switched_off.push_back(language.langid);
      }
    }
    profiles->Release();
  }
  return setup;
}

LayoutTraits ReadLayoutDll(const std::wstring& dll_name) {
  LayoutTraits traits;
  if (dll_name.empty() ||
      dll_name.find_first_of(L"\\/") != std::wstring::npos) {
    return traits;
  }
  HMODULE module =
      ::LoadLibraryExW(dll_name.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (module == nullptr) {
    return traits;
  }
  using DescriptorFn = KbdTables*(WINAPI*)();
  const auto descriptor = reinterpret_cast<DescriptorFn>(
      ::GetProcAddress(module, "KbdLayerDescriptor"));
  const KbdTables* tables = descriptor != nullptr ? descriptor() : nullptr;
  if (tables == nullptr) {
    ::FreeLibrary(module);
    return traits;
  }
  traits.known = true;
  traits.has_altgr = (tables->locale_flags & kLocaleFlagAltGr) != 0;

  // Right Ctrl is the extended scan code 0x1D.
  for (const KbdVscVk* e0 = tables->vsc_to_vk_e0; e0 != nullptr && e0->vsc;
       ++e0) {
    if (e0->vsc == 0x1D) {
      traits.right_ctrl_taken = (e0->vk & 0xFF) != VK_RCONTROL;
    }
  }

  // The characters typed with AltGr (Ctrl+Alt) and Shift+AltGr.
  const KbdModifiers* modifiers = tables->char_modifiers;
  std::map<BYTE, std::vector<uint16_t>> scan_codes_of_vk;
  for (uint16_t scan_code : kMainBlockScanCodes) {
    if (scan_code < tables->max_vsc_to_vk) {
      scan_codes_of_vk[tables->vsc_to_vk[scan_code] & 0xFF].push_back(
          scan_code);
    }
  }
  if (traits.has_altgr && modifiers != nullptr) {
    for (const bool with_shift : {false, true}) {
      const BYTE bits = kKbdCtrl | kKbdAlt | (with_shift ? kKbdShift : 0);
      if (bits > modifiers->max_mod_bits) {
        continue;
      }
      const BYTE column = modifiers->mod_number[bits];
      if (column == kShiftInvalid) {
        continue;
      }
      for (const KbdVkToWcharTable* table = tables->vk_to_wchar_tables;
           table != nullptr && table->rows != nullptr; ++table) {
        if (column >= table->modifications) {
          continue;
        }
        for (const BYTE* row = table->rows; row[0] != 0;
             row += table->row_size) {
          const auto it = scan_codes_of_vk.find(row[0]);
          if (row[0] == kVkDeadRow || it == scan_codes_of_vk.end()) {
            continue;
          }
          WCHAR wch = reinterpret_cast<const WCHAR*>(row + 2)[column];
          if (wch == kWchDead) {
            // The dead key's own character is on the next row.
            const BYTE* next = row + table->row_size;
            wch = next[0] == kVkDeadRow
                      ? reinterpret_cast<const WCHAR*>(next + 2)[column]
                      : kWchNone;
          }
          if (wch < 0x20 || wch == kWchNone || wch == kWchLigature ||
              wch == kWchDead) {
            continue;
          }
          for (uint16_t scan_code : it->second) {
            traits.altgr_characters.push_back(
                {scan_code, with_shift, WideToUtf8(std::wstring(1, wch))});
          }
        }
      }
    }
  }
  ::FreeLibrary(module);
  return traits;
}

LayoutTraits WindowsKeyboard::ReadLayout(uint32_t klid) {
  wchar_t key[96] = {};
  swprintf_s(key,
             L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts\\%08X",
             klid);
  LayoutTraits traits =
      ReadLayoutDll(RegString(HKEY_LOCAL_MACHINE, key, L"Layout File"));
  traits.name = WideToUtf8(RegString(HKEY_LOCAL_MACHINE, key, L"Layout Text"));
  return traits;
}

bool WindowsKeyboard::RemoveImeFromKeyboardList(uint16_t langid) {
  // InstallLayoutOrTip is documented but has no import library.
  using InstallFn = BOOL(WINAPI*)(LPCWSTR, DWORD);
  constexpr DWORD kIlotUninstall = 0x00000001;
  HMODULE input = ::LoadLibraryExW(L"input.dll", nullptr,
                                   LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (input == nullptr) {
    return false;
  }
  const auto install = reinterpret_cast<InstallFn>(
      ::GetProcAddress(input, "InstallLayoutOrTip"));
  const bool ok = install != nullptr &&
                  install(ImeProfileString(langid).c_str(), kIlotUninstall);
  ::FreeLibrary(input);
  return ok;
}

bool WindowsKeyboard::SwitchImeOn(uint16_t langid) {
  ITfInputProcessorProfiles* profiles = CreateProfiles();
  if (profiles == nullptr) {
    return false;
  }
  const HRESULT hr = profiles->EnableLanguageProfile(
      TsfProfile::GetTextServiceGuid(), langid, TsfProfile::GetProfileGuid(),
      TRUE);
  profiles->Release();
  return SUCCEEDED(hr);
}

}  // namespace aplime
}  // namespace win32
}  // namespace mozc
