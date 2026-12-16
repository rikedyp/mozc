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


// The APL IME settings program: a small Win32 dialog for the APL layout,
// the APL shift keys and the prefix key, and the keyboard layout check.
// The text service's input-mode button opens it.
//
// It reads and writes the settings only through apl::LoadSettings and
// apl::SaveSettings (SaveSettingsForAllApps, which keeps the file readable
// by sandboxed apps), and the text service picks a change up at the next
// focus change.
//
// Command line, for scripts and tests:
//   aplime_settings --check [--out=FILE]   prints the keyboard check
//   aplime_settings --repair [--out=FILE]  runs the repair, then the check
// Output goes to FILE (UTF-8) or to the standard output. The exit code is
// 0 if nothing is left to report, 1 otherwise, 2 if a repair call failed.

// clang-format off
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
// clang-format on

#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "apl/settings.h"
#include "apl/settings_path.h"
#include "base/win32/wide_char.h"
#include "win32/aplime/layout_check.h"
#include "win32/aplime/settings_acl.h"
#include "win32/aplime/settings_resource.h"
#include "win32/aplime/windows_keyboard.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

constexpr wchar_t kLayoutOff[] = L"Off";

// The help for the APL key positions field. (The core gains its own copy of
// these strings; switch to them when they arrive.)
constexpr wchar_t kLayoutHelp[] =
    L"Where the APL glyphs sit on the keys. UK and US differ only in \u22A2 "
    L"and \u22A3, which go on the key left of Z (UK) or on backslash (US). "
    L"This does not change the keyboard layout you type ordinary text with.";

// The name shown for a stored layout locale.
std::wstring LayoutDisplayName(absl::string_view locale) {
  if (locale == "en-GB") return L"UK";
  if (locale == "en-US") return L"US";
  return Utf8ToWide(locale);
}

struct DialogState {
  std::filesystem::path path;
  std::vector<std::string> locales;
  WindowsKeyboard keyboard;
  std::vector<std::string> repair_log;
};

std::wstring ToEditText(absl::string_view utf8) {
  // Edit controls want CR LF.
  std::wstring text;
  for (wchar_t c : Utf8ToWide(utf8)) {
    if (c == L'\n') text += L'\r';
    text += c;
  }
  return text;
}

std::string FindingsText(const std::vector<Finding>& findings) {
  if (findings.empty()) {
    return "No problems found with your keyboard setup.";
  }
  std::vector<std::string> parts;
  for (const Finding& finding : findings) {
    parts.push_back(absl::StrCat(finding.repairable() ? "[Repair] " : "- ",
                                 finding.message));
  }
  return absl::StrJoin(parts, "\n\n");
}

apl::Settings SettingsFromDialog(HWND dialog, const apl::Settings& base) {
  apl::Settings settings = base;
  // Each item holds the index of its locale in the dialog's list, or -1 for
  // off.
  HWND combo = ::GetDlgItem(dialog, IDC_LAYOUT);
  const LRESULT item = ::SendMessageW(combo, CB_GETCURSEL, 0, 0);
  const auto* locales = reinterpret_cast<const std::vector<std::string>*>(
      ::GetPropW(dialog, L"aplime.locales"));
  if (item != CB_ERR && locales != nullptr) {
    const LRESULT index = ::SendMessageW(combo, CB_GETITEMDATA, item, 0);
    settings.layout = index >= 0 && static_cast<size_t>(index) < locales->size()
                          ? (*locales)[index]
                          : std::string();
  }
  settings.shift_right_ctrl =
      ::IsDlgButtonChecked(dialog, IDC_SHIFT_RIGHT_CTRL) == BST_CHECKED;
  settings.shift_right_alt =
      ::IsDlgButtonChecked(dialog, IDC_SHIFT_RIGHT_ALT) == BST_CHECKED;
  settings.shift_left_ctrl =
      ::IsDlgButtonChecked(dialog, IDC_SHIFT_LEFT_CTRL) == BST_CHECKED;
  settings.shift_meta =
      ::IsDlgButtonChecked(dialog, IDC_SHIFT_META) == BST_CHECKED;
  wchar_t prefix[8] = {};
  ::GetDlgItemTextW(dialog, IDC_PREFIX, prefix, 8);
  settings.prefix_key = WideToUtf8(prefix);
  return settings;
}

void ShowSettings(HWND dialog, const apl::Settings& settings,
                  std::vector<std::string>* locales) {
  locales->clear();
  for (absl::string_view locale : apl::Layout::Locales()) {
    locales->emplace_back(locale);
  }
  if (!settings.layout.empty() &&
      std::find(locales->begin(), locales->end(), settings.layout) ==
          locales->end()) {
    // Keep a layout this version does not know rather than drop it.
    locales->push_back(settings.layout);
  }
  ::SetPropW(dialog, L"aplime.locales", locales);
  HWND combo = ::GetDlgItem(dialog, IDC_LAYOUT);
  ::SendMessageW(combo, CB_RESETCONTENT, 0, 0);
  for (size_t i = 0; i < locales->size(); ++i) {
    const LRESULT item = ::SendMessageW(
        combo, CB_ADDSTRING, 0,
        reinterpret_cast<LPARAM>(LayoutDisplayName((*locales)[i]).c_str()));
    ::SendMessageW(combo, CB_SETITEMDATA, item, static_cast<LPARAM>(i));
    if ((*locales)[i] == settings.layout) {
      ::SendMessageW(combo, CB_SETCURSEL, item, 0);
    }
  }
  const LRESULT off = ::SendMessageW(combo, CB_ADDSTRING, 0,
                                     reinterpret_cast<LPARAM>(kLayoutOff));
  ::SendMessageW(combo, CB_SETITEMDATA, off, static_cast<LPARAM>(-1));
  if (settings.layout.empty()) {
    ::SendMessageW(combo, CB_SETCURSEL, off, 0);
  }
  ::CheckDlgButton(dialog, IDC_SHIFT_RIGHT_CTRL,
                   settings.shift_right_ctrl ? BST_CHECKED : BST_UNCHECKED);
  ::CheckDlgButton(dialog, IDC_SHIFT_RIGHT_ALT,
                   settings.shift_right_alt ? BST_CHECKED : BST_UNCHECKED);
  ::CheckDlgButton(dialog, IDC_SHIFT_LEFT_CTRL,
                   settings.shift_left_ctrl ? BST_CHECKED : BST_UNCHECKED);
  ::CheckDlgButton(dialog, IDC_SHIFT_META,
                   settings.shift_meta ? BST_CHECKED : BST_UNCHECKED);
  ::SendDlgItemMessageW(dialog, IDC_PREFIX, EM_SETLIMITTEXT, 2, 0);
  ::SetDlgItemTextW(dialog, IDC_PREFIX,
                    Utf8ToWide(settings.prefix_key).c_str());
}

// Gives the APL key positions field and its label a tooltip.
void AddLayoutHelp(HWND dialog) {
  HWND tooltip = ::CreateWindowExW(
      0, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP, CW_USEDEFAULT,
      CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, dialog, nullptr,
      reinterpret_cast<HINSTANCE>(::GetWindowLongPtrW(dialog, GWLP_HINSTANCE)),
      nullptr);
  if (tooltip == nullptr) {
    return;
  }
  ::SendMessageW(tooltip, TTM_SETMAXTIPWIDTH, 0, 360);
  ::SendMessageW(tooltip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
  for (int id : {IDC_LAYOUT_LABEL, IDC_LAYOUT}) {
    TOOLINFOW tool = {sizeof(tool)};
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = dialog;
    tool.uId = reinterpret_cast<UINT_PTR>(::GetDlgItem(dialog, id));
    tool.lpszText = const_cast<wchar_t*>(kLayoutHelp);
    ::SendMessageW(tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
  }
}

void RunCheck(HWND dialog, DialogState* state) {
  const apl::Settings settings = SettingsFromDialog(dialog, apl::Settings());
  const std::vector<Finding> findings =
      CheckKeyboard(state->keyboard, settings);
  std::string text;
  if (!state->repair_log.empty()) {
    text = absl::StrCat("Repair:\n", absl::StrJoin(state->repair_log, "\n"),
                        "\n\n");
  }
  absl::StrAppend(&text, FindingsText(findings));
  ::SetDlgItemTextW(dialog, IDC_FINDINGS, ToEditText(text).c_str());
  ::EnableWindow(::GetDlgItem(dialog, IDC_REPAIR), AnyRepairable(findings));
}

bool Save(HWND dialog, DialogState* state) {
  // Start from the file, so that fields this dialog does not show are kept.
  absl::StatusOr<apl::Settings> current = apl::LoadSettings(state->path);
  const apl::Settings settings =
      SettingsFromDialog(dialog, current.ok() ? *current : apl::Settings());
  const absl::Status status = SaveSettingsForAllApps(state->path, settings);
  if (!status.ok()) {
    ::MessageBoxW(dialog,
                  ToEditText(absl::StrCat("The settings could not be saved: ",
                                          status.message()))
                      .c_str(),
                  L"APL IME settings", MB_OK | MB_ICONERROR);
    return false;
  }
  ::SetDlgItemTextW(dialog, IDC_STATUS, L"Saved.");
  return true;
}

INT_PTR CALLBACK DialogProc(HWND dialog, UINT message, WPARAM wparam,
                            LPARAM lparam) {
  auto* state =
      reinterpret_cast<DialogState*>(::GetWindowLongPtrW(dialog, DWLP_USER));
  switch (message) {
    case WM_INITDIALOG: {
      state = reinterpret_cast<DialogState*>(lparam);
      ::SetWindowLongPtrW(dialog, DWLP_USER, lparam);
      absl::StatusOr<apl::Settings> settings = apl::LoadSettings(state->path);
      if (!settings.ok()) {
        ::SetDlgItemTextW(dialog, IDC_STATUS,
                          L"Settings file unreadable; showing defaults.");
        settings = apl::Settings();
      }
      ShowSettings(dialog, *settings, &state->locales);
      AddLayoutHelp(dialog);
      RunCheck(dialog, state);
      return TRUE;
    }
    case WM_COMMAND:
      switch (LOWORD(wparam)) {
        case IDC_SHIFT_RIGHT_CTRL:
        case IDC_SHIFT_RIGHT_ALT:
        case IDC_SHIFT_LEFT_CTRL:
        case IDC_SHIFT_META:
          if (HIWORD(wparam) == BN_CLICKED) {
            ::SetDlgItemTextW(dialog, IDC_STATUS, L"");
            RunCheck(dialog, state);
          }
          return TRUE;
        case IDC_LAYOUT:
          if (HIWORD(wparam) == CBN_SELCHANGE) {
            ::SetDlgItemTextW(dialog, IDC_STATUS, L"");
            RunCheck(dialog, state);
          }
          return TRUE;
        case IDC_CHECK:
          state->repair_log.clear();
          RunCheck(dialog, state);
          return TRUE;
        case IDC_REPAIR:
          state->repair_log.clear();
          RepairKeyboard(state->keyboard, &state->repair_log);
          RunCheck(dialog, state);
          return TRUE;
        case IDC_APPLY:
          Save(dialog, state);
          return TRUE;
        case IDOK:
          if (Save(dialog, state)) {
            ::EndDialog(dialog, IDOK);
          }
          return TRUE;
        case IDCANCEL:
          ::EndDialog(dialog, IDCANCEL);
          return TRUE;
      }
      break;
    case WM_DESTROY:
      ::RemovePropW(dialog, L"aplime.locales");
      break;
  }
  return FALSE;
}

void WriteOutput(const std::wstring& out_file, const std::string& text) {
  HANDLE handle = INVALID_HANDLE_VALUE;
  bool close = false;
  if (!out_file.empty()) {
    handle = ::CreateFileW(out_file.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    close = true;
  } else {
    handle = ::GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
      if (::AttachConsole(ATTACH_PARENT_PROCESS)) {
        handle = ::GetStdHandle(STD_OUTPUT_HANDLE);
      }
    }
  }
  if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
    return;
  }
  DWORD written = 0;
  ::WriteFile(handle, text.data(), static_cast<DWORD>(text.size()), &written,
              nullptr);
  if (close) {
    ::CloseHandle(handle);
  }
}

int RunCommandLine(bool repair, const std::wstring& out_file) {
  WindowsKeyboard keyboard;
  std::string text;
  bool repair_ok = true;
  if (repair) {
    std::vector<std::string> log;
    repair_ok = RepairKeyboard(keyboard, &log);
    text = absl::StrCat("Repair:\n", absl::StrJoin(log, "\n"), "\n\n");
  }
  absl::StatusOr<apl::Settings> settings =
      apl::LoadSettings(apl::DefaultSettingsPath());
  const std::vector<Finding> findings =
      CheckKeyboard(keyboard, settings.ok() ? *settings : apl::Settings());
  absl::StrAppend(&text, FindingsText(findings), "\n");
  WriteOutput(out_file, text);
  if (!repair_ok) {
    return 2;
  }
  return findings.empty() ? 0 : 1;
}

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
  using namespace ::mozc::win32::aplime;
  if (FAILED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
    return 3;
  }
  bool check = false;
  bool repair = false;
  std::wstring out_file;
  int argc = 0;
  wchar_t** argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
  for (int i = 1; argv != nullptr && i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg == L"--check") {
      check = true;
    } else if (arg == L"--repair") {
      repair = true;
    } else if (arg.starts_with(L"--out=")) {
      out_file = arg.substr(6);
    }
  }
  ::LocalFree(argv);
  int result = 0;
  if (check || repair) {
    result = RunCommandLine(repair, out_file);
  } else {
    INITCOMMONCONTROLSEX controls = {
        sizeof(controls),
        ICC_STANDARD_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES};
    ::InitCommonControlsEx(&controls);
    DialogState state;
    state.path = ::mozc::apl::DefaultSettingsPath();
    ::DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), nullptr,
                      DialogProc, reinterpret_cast<LPARAM>(&state));
  }
  ::CoUninitialize();
  return result;
}
