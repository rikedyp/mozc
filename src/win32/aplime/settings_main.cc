// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause


// The APL IME settings program: a small Win32 dialog for the APL layout,
// the APL shift keys and the prefix key, and the keyboard layout check.
// The text service's input-mode button opens it.
//
// It reads and writes the settings only through apl::LoadSettings and
// apl::SaveSettings (SaveSettingsForAllApps, which keeps the file readable
// by sandboxed apps), and the text service picks a change up at the next
// focus change.
//
// The text service runs it with --report-error when it finds something wrong
// in the settings file. It then opens only if the file is still wrong, and only
// once for each version of the file: every application has its own text
// service, and each of them reports the error.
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
#include <cstdint>
#include <cwchar>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "apl/layout.h"
#include "apl/settings.h"
#include "apl/settings_path.h"
#include "base/win32/wide_char.h"
#include "win32/aplime/layout_check.h"
#include "win32/aplime/settings_acl.h"
#include "win32/aplime/settings_resource.h"
#include "win32/aplime/windows_keyboard.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

constexpr wchar_t kLayoutOff[] = L"Off";

// Posted to the dialog once it is open: show DialogState::load_error.
constexpr UINT kShowLoadErrorMessage = WM_APP + 1;

// Where AlreadyReported() keeps the time of the file it last answered for. The
// key is volatile: it is gone when the person logs off.
constexpr wchar_t kReportedErrorKey[] = L"Software\\APL IME reported error";
constexpr wchar_t kReportedErrorValue[] = L"FileTime";
constexpr wchar_t kReportedErrorMutex[] = L"Local\\AplImeReportedError";

// The name shown for a stored layout locale, from the core.
std::wstring LayoutDisplayName(std::string_view locale) {
  return Utf8ToWide(apl::Layout::DisplayName(locale));
}

struct DialogState {
  std::filesystem::path path;
  std::string load_error;  // What could not be read, or empty.
  std::vector<std::string> locales;
  WindowsKeyboard keyboard;
  std::vector<std::string> repair_log;
};

std::wstring ToEditText(std::string_view utf8) {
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
    parts.push_back((finding.repairable() ? "[Repair] " : "- ") +
                    finding.message);
  }
  return Join(parts, "\n\n");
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
  settings.shift_left_alt =
      ::IsDlgButtonChecked(dialog, IDC_SHIFT_LEFT_ALT) == BST_CHECKED;
  settings.shift_caps_lock =
      ::IsDlgButtonChecked(dialog, IDC_SHIFT_CAPS_LOCK) == BST_CHECKED;
  wchar_t prefix[8] = {};
  ::GetDlgItemTextW(dialog, IDC_PREFIX, prefix, 8);
  settings.prefix_key = WideToUtf8(prefix);
  return settings;
}

void ShowSettings(HWND dialog, const apl::Settings& settings,
                  std::vector<std::string>* locales) {
  locales->clear();
  for (std::string_view locale : apl::Layout::Locales()) {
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
  ::CheckDlgButton(dialog, IDC_SHIFT_LEFT_ALT,
                   settings.shift_left_alt ? BST_CHECKED : BST_UNCHECKED);
  ::CheckDlgButton(dialog, IDC_SHIFT_CAPS_LOCK,
                   settings.shift_caps_lock ? BST_CHECKED : BST_UNCHECKED);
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
  // The core's help text; the tooltip control keeps its own copy.
  std::wstring help = Utf8ToWide(apl::kLayoutHelp);
  for (int id : {IDC_LAYOUT_LABEL, IDC_LAYOUT}) {
    TOOLINFOW tool = {sizeof(tool)};
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = dialog;
    tool.uId = reinterpret_cast<UINT_PTR>(::GetDlgItem(dialog, id));
    tool.lpszText = help.data();
    ::SendMessageW(tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
  }
}

void RunCheck(HWND dialog, DialogState* state) {
  const apl::Settings settings = SettingsFromDialog(dialog, apl::Settings());
  const std::vector<Finding> findings =
      CheckKeyboard(state->keyboard, settings);
  std::string text;
  if (!state->repair_log.empty()) {
    text = "Repair:\n" + Join(state->repair_log, "\n") + "\n\n";
  }
  text += FindingsText(findings);
  ::SetDlgItemTextW(dialog, IDC_FINDINGS, ToEditText(text).c_str());
  ::EnableWindow(::GetDlgItem(dialog, IDC_REPAIR), AnyRepairable(findings));
}

bool Save(HWND dialog, DialogState* state) {
  // Start from the file, so that fields this dialog does not show are kept.
  const apl::Settings settings = SettingsFromDialog(
      dialog, apl::LoadSettings(state->path).settings);
  const std::expected<void, std::string> saved =
      SaveSettingsForAllApps(state->path, settings);
  if (!saved.has_value()) {
    ::MessageBoxW(dialog,
                  ToEditText("The settings could not be saved: " + saved.error())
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
      const apl::LoadedSettings loaded = apl::LoadSettings(state->path);
      state->load_error = loaded.error;
      ShowSettings(dialog, loaded.settings, &state->locales);
      AddLayoutHelp(dialog);
      RunCheck(dialog, state);
      if (!state->load_error.empty()) {
        ::PostMessageW(dialog, kShowLoadErrorMessage, 0, 0);
      }
      return TRUE;
    }
    case kShowLoadErrorMessage:
      ::MessageBoxW(
          dialog,
          ToEditText("Some APL IME settings could not be read, so their "
                     "defaults are used. Saving replaces them.\n\n" +
                     state->load_error)
              .c_str(),
          L"APL IME settings", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
      return TRUE;
    case WM_COMMAND:
      switch (LOWORD(wparam)) {
        case IDC_SHIFT_RIGHT_CTRL:
        case IDC_SHIFT_RIGHT_ALT:
        case IDC_SHIFT_LEFT_CTRL:
        case IDC_SHIFT_LEFT_ALT:
        case IDC_SHIFT_CAPS_LOCK:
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

// True if this was already called in this login session for the file at |path|
// as it is now, by any process.
bool AlreadyReported(const std::filesystem::path& path) {
  std::error_code ec;
  const int64_t time =
      std::filesystem::last_write_time(path, ec).time_since_epoch().count();
  if (ec) {
    return false;
  }
  // Several applications may find the error at the same moment.
  HANDLE mutex = ::CreateMutexW(nullptr, FALSE, kReportedErrorMutex);
  if (mutex != nullptr) {
    ::WaitForSingleObject(mutex, 5000);
  }
  bool reported = false;
  HKEY key = nullptr;
  if (::RegCreateKeyExW(HKEY_CURRENT_USER, kReportedErrorKey, 0, nullptr,
                        REG_OPTION_VOLATILE, KEY_QUERY_VALUE | KEY_SET_VALUE,
                        nullptr, &key, nullptr) == ERROR_SUCCESS) {
    int64_t last = 0;
    DWORD size = sizeof(last);
    reported = ::RegGetValueW(key, nullptr, kReportedErrorValue,
                              RRF_RT_REG_QWORD, nullptr, &last,
                              &size) == ERROR_SUCCESS &&
               last == time;
    if (!reported) {
      ::RegSetValueExW(key, kReportedErrorValue, 0, REG_QWORD,
                       reinterpret_cast<const BYTE*>(&time), sizeof(time));
    }
    ::RegCloseKey(key);
  }
  if (mutex != nullptr) {
    ::ReleaseMutex(mutex);
    ::CloseHandle(mutex);
  }
  return reported;
}

// Whether there is an error that has not been reported yet; it then counts as
// reported. The file may be fine by now, e.g. because an editor was still
// writing it.
bool ShouldReportError() {
  const std::filesystem::path path = apl::DefaultSettingsPath();
  return !apl::LoadSettings(path).error.empty() && !AlreadyReported(path);
}

int RunCommandLine(bool repair, const std::wstring& out_file) {
  WindowsKeyboard keyboard;
  std::string text;
  bool repair_ok = true;
  if (repair) {
    std::vector<std::string> log;
    repair_ok = RepairKeyboard(keyboard, &log);
    text = "Repair:\n" + Join(log, "\n") + "\n\n";
  }
  const std::vector<Finding> findings = CheckKeyboard(
      keyboard, apl::LoadSettings(apl::DefaultSettingsPath()).settings);
  text += FindingsText(findings) + "\n";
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
  bool report_error = false;
  std::wstring out_file;
  int argc = 0;
  wchar_t** argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
  for (int i = 1; argv != nullptr && i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg == L"--check") {
      check = true;
    } else if (arg == L"--repair") {
      repair = true;
    } else if (arg == L"--report-error") {
      report_error = true;
    } else if (arg.starts_with(L"--out=")) {
      out_file = arg.substr(6);
    }
  }
  ::LocalFree(argv);
  int result = 0;
  if (check || repair) {
    result = RunCommandLine(repair, out_file);
  } else if (ShouldReportError() || !report_error) {
    // ShouldReportError() comes first because it also notes that the error is
    // reported. The dialog shows it, and the text service in this process would
    // otherwise report it again.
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
