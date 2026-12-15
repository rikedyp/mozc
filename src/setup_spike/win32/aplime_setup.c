// SPIKE: APL IME settings dialog, native Win32 (dialog resource + DialogProc).
// Settings live in %APPDATA%\aplime\settings.conf (INI, section [apl]).
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>

#include "resource.h"

static const wchar_t *const kLayouts[] = {L"en-GB", L"en-US"};
static const wchar_t *const kShiftKeys[] = {
    L"shift_altgr", L"shift_left_ctrl", L"shift_right_ctrl", L"shift_meta"};
static const int kShiftIds[] = {IDC_SHIFT_ALTGR, IDC_SHIFT_LEFT_CTRL,
                                IDC_SHIFT_RIGHT_CTRL, IDC_SHIFT_META};
static const wchar_t *const kShiftDefaults[] = {L"true", L"false", L"false",
                                                L"false"};
static wchar_t g_path[MAX_PATH];

static void Load(HWND dlg) {
  wchar_t buf[64];
  HWND combo = GetDlgItem(dlg, IDC_LAYOUT);
  for (int i = 0; i < 2; ++i)
    SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)kLayouts[i]);
  GetPrivateProfileString(L"apl", L"layout", kLayouts[0], buf, 64, g_path);
  if (SendMessage(combo, CB_SELECTSTRING, (WPARAM)-1, (LPARAM)buf) == CB_ERR)
    SendMessage(combo, CB_SETCURSEL, 0, 0);
  for (int i = 0; i < 4; ++i) {
    GetPrivateProfileString(L"apl", kShiftKeys[i], kShiftDefaults[i], buf, 64,
                            g_path);
    CheckDlgButton(dlg, kShiftIds[i],
                   lstrcmpi(buf, L"true") == 0 ? BST_CHECKED : BST_UNCHECKED);
  }
  GetPrivateProfileString(L"apl", L"prefix_key", L"", buf, 64, g_path);
  SendDlgItemMessage(dlg, IDC_PREFIX, EM_SETLIMITTEXT, 1, 0);
  SetDlgItemText(dlg, IDC_PREFIX, buf);
}

static void Save(HWND dlg) {
  wchar_t buf[64];
  GetDlgItemText(dlg, IDC_LAYOUT, buf, 64);
  WritePrivateProfileString(L"apl", L"layout", buf, g_path);
  for (int i = 0; i < 4; ++i)
    WritePrivateProfileString(
        L"apl", kShiftKeys[i],
        IsDlgButtonChecked(dlg, kShiftIds[i]) == BST_CHECKED ? L"true"
                                                             : L"false",
        g_path);
  GetDlgItemText(dlg, IDC_PREFIX, buf, 64);
  WritePrivateProfileString(L"apl", L"prefix_key", buf, g_path);
}

static INT_PTR CALLBACK DialogProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_INITDIALOG:
      Load(dlg);
      return TRUE;
    case WM_COMMAND:
      switch (LOWORD(wp)) {
        case IDOK:
          Save(dlg);
          EndDialog(dlg, IDOK);
          return TRUE;
        case IDC_APPLY:
          Save(dlg);
          return TRUE;
        case IDCANCEL:
          EndDialog(dlg, IDCANCEL);
          return TRUE;
      }
      break;
  }
  return FALSE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE prev, PWSTR cmd, int show) {
  if (FAILED(SHGetFolderPath(NULL, CSIDL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0,
                             g_path)))
    return 1;
  PathAppend(g_path, L"aplime");
  CreateDirectory(g_path, NULL);
  PathAppend(g_path, L"settings.conf");
  return DialogBoxParam(instance, MAKEINTRESOURCE(IDD_SETUP), NULL, DialogProc,
                        0) == -1;
}
