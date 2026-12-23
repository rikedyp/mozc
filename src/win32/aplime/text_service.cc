// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The APL IME text service: a TSF text input processor that runs the APL
// core in-process. Each key press is turned into an apl::KeyInput (key_translator.h), the core
// decides, and the text service either inserts the glyph or leaves the key
// to the application, so the person's own layout, dead keys and shortcuts
// work as usual.
//
// Settings are read with apl::SettingsFile from the per-user settings file,
// and read again when the text service is activated, when a document gets
// focus and when the app's thread gets focus. The settings program writes
// the file so that sandboxed apps can read it (settings_acl.h).
//
// The input-mode button (the taskbar input indicator) has a menu that opens
// the settings program, aplime_settings.exe next to this DLL. The text service
// also opens it, with --report-error, when it finds something wrong in the
// settings file.

// clang-format off
#include <windows.h>
#include <msctf.h>
#include <ctffunc.h>
#include <ctfutb.h>
#include <objbase.h>
#include <olectl.h>
// clang-format on

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "apl/core.h"
#include "apl/layout.h"
#include "apl/settings.h"
#include "apl/settings_path.h"
#include "base/dom_code.h"
#include "base/win32/wide_char.h"
#include "win32/aplime/key_translator.h"
#include "win32/base/text_icon.h"
#include "win32/base/tsf_profile.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uuid.lib")

namespace mozc {
namespace win32 {
namespace aplime {
namespace {

constexpr wchar_t kSettingsProgram[] = L"aplime_settings.exe";
constexpr wchar_t kDescription[] = L"APL IME";
constexpr wchar_t kSettingsMenuText[] = L"APL IME settings...";
constexpr UINT kSettingsMenuId = 1;
constexpr DWORD kLangBarCookie = 0x41504C31;  // "APL1"

// Debug log, written only if the directory exists (create it, and let ALL
// APPLICATION PACKAGES write to it, to see sandboxed apps too). It records
// activation and settings, never keys.
constexpr wchar_t kLogDir[] = L"C:\\ProgramData\\AplImeLog";
constexpr wchar_t kLogFile[] = L"C:\\ProgramData\\AplImeLog\\tip.log";

HINSTANCE g_module = nullptr;
std::atomic<LONG> g_lock_count{0};

bool IsDown(int vk) { return (::GetKeyState(vk) & 0x8000) != 0; }

// Marks the Caps Lock presses that PressCapsLockAgain() injects ("APLC").
constexpr ULONG_PTR kInjectedCapsLock = 0x41504C43;
// How long an injected press is expected to take to come back.
constexpr ULONGLONG kInjectedCapsLockTimeoutMs = 500;

// Releases Caps Lock and presses it again, which flips the lock once more.
// The key is left down, as the user holds it. Returns false if Windows
// refused the input.
bool PressCapsLockAgain() {
  INPUT inputs[2] = {};
  for (INPUT& input : inputs) {
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = VK_CAPITAL;
    input.ki.dwExtraInfo = kInjectedCapsLock;
  }
  inputs[0].ki.dwFlags = KEYEVENTF_KEYUP;
  return ::SendInput(2, inputs, sizeof(INPUT)) == 2;
}

std::wstring HostProcessName() {
  wchar_t path[MAX_PATH] = {};
  ::GetModuleFileNameW(nullptr, path, MAX_PATH);
  const wchar_t* name = wcsrchr(path, L'\\');
  return name != nullptr ? name + 1 : path;
}

void Log(const wchar_t* format, ...) {
  if (::GetFileAttributesW(kLogDir) == INVALID_FILE_ATTRIBUTES) {
    return;
  }
  wchar_t buffer[1024] = {};
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(buffer, _TRUNCATE, format, args);
  va_end(args);
  const std::string line =
      WideToUtf8(HostProcessName() + L" " + buffer) + "\r\n";
  HANDLE file = ::CreateFileW(kLogFile, FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return;
  }
  DWORD written = 0;
  ::WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written,
              nullptr);
  ::CloseHandle(file);
}

bool IsInAppContainer() {
  HANDLE token = nullptr;
  if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) {
    return false;
  }
  DWORD value = 0;
  DWORD size = 0;
  const BOOL ok = ::GetTokenInformation(token, TokenIsAppContainer, &value,
                                        sizeof(value), &size);
  ::CloseHandle(token);
  return ok && value != 0;
}

// True if the active layout types characters with Ctrl+Alt, i.e. has AltGr.
// (On such a layout Windows reports a fake Left Ctrl with Right Alt.)
bool LayoutHasAltGr(HKL hkl) {
  BYTE state[256] = {};
  state[VK_CONTROL] = state[VK_LCONTROL] = 0x80;
  state[VK_MENU] = state[VK_RMENU] = 0x80;
  constexpr UINT kDoNotChangeKeyboardState = 1 << 2;
  for (UINT scan_code = 0x02; scan_code <= 0x35; ++scan_code) {
    const UINT vk = ::MapVirtualKeyExW(scan_code, MAPVK_VSC_TO_VK, hkl);
    if (vk == 0) {
      continue;
    }
    wchar_t text[8] = {};
    const int length = ::ToUnicodeEx(vk, scan_code, state, text, 8,
                                     kDoNotChangeKeyboardState, hkl);
    if (length < 0 || (length > 0 && text[0] >= 0x20)) {
      return true;
    }
  }
  return false;
}

ModifierKeys CurrentModifierKeys() {
  ModifierKeys keys;
  keys.left_shift = IsDown(VK_LSHIFT);
  keys.right_shift = IsDown(VK_RSHIFT);
  keys.left_ctrl = IsDown(VK_LCONTROL);
  keys.right_ctrl = IsDown(VK_RCONTROL);
  keys.left_alt = IsDown(VK_LMENU);
  keys.right_alt = IsDown(VK_RMENU);
  keys.left_win = IsDown(VK_LWIN);
  keys.right_win = IsDown(VK_RWIN);
  keys.caps_lock = IsDown(VK_CAPITAL);
  return keys;
}

// True in contexts where a keyboard must stay out of the way: Windows marks
// password and other no-IME contexts with these compartments.
bool IsDisabledContext(ITfContext* context) {
  ITfCompartmentMgr* manager = nullptr;
  if (FAILED(context->QueryInterface(IID_ITfCompartmentMgr,
                                     reinterpret_cast<void**>(&manager)))) {
    return false;
  }
  bool disabled = false;
  for (const GUID* guid :
       {&GUID_COMPARTMENT_KEYBOARD_DISABLED, &GUID_COMPARTMENT_EMPTYCONTEXT}) {
    ITfCompartment* compartment = nullptr;
    if (FAILED(manager->GetCompartment(*guid, &compartment))) {
      continue;
    }
    VARIANT value;
    ::VariantInit(&value);
    if (compartment->GetValue(&value) == S_OK && value.vt == VT_I4 &&
        value.lVal != 0) {
      disabled = true;
    }
    ::VariantClear(&value);
    compartment->Release();
  }
  manager->Release();
  return disabled;
}

// Opens the settings program, which sits next to this DLL.
void LaunchSettings(const std::wstring& arguments = L"") {
  wchar_t path[MAX_PATH] = {};
  if (::GetModuleFileNameW(g_module, path, MAX_PATH) == 0) {
    return;
  }
  const std::wstring program =
      (std::filesystem::path(path).parent_path() / kSettingsProgram).wstring();
  std::wstring command_line = L"\"" + program + L"\" " + arguments;
  STARTUPINFOW startup = {};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process = {};
  const BOOL ok = ::CreateProcessW(program.c_str(), command_line.data(),
                                   nullptr, nullptr, FALSE, 0, nullptr,
                                   nullptr, &startup, &process);
  Log(L"launch settings ok=%d error=%lu", ok, ok ? 0 : ::GetLastError());
  if (ok) {
    ::CloseHandle(process.hThread);
    ::CloseHandle(process.hProcess);
  }
}

// Base for the small COM objects here: reference counting and the DLL lock.
template <typename Derived>
class RefCounted {
 public:
  RefCounted() { ++g_lock_count; }
  virtual ~RefCounted() { --g_lock_count; }
  ULONG DoAddRef() { return ++ref_count_; }
  ULONG DoRelease() {
    const ULONG count = --ref_count_;
    if (count == 0) {
      delete static_cast<Derived*>(this);
    }
    return count;
  }

 private:
  std::atomic<ULONG> ref_count_{1};
};

// Inserts |text| at the selection and puts the caret after it.
class InsertTextSession final : public ITfEditSession,
                                public RefCounted<InsertTextSession> {
 public:
  InsertTextSession(ITfContext* context, std::wstring text)
      : context_(context), text_(std::move(text)) {
    context_->AddRef();
  }
  ~InsertTextSession() override { context_->Release(); }

  STDMETHODIMP QueryInterface(REFIID iid, void** object) override {
    if (object == nullptr) {
      return E_INVALIDARG;
    }
    if (::IsEqualIID(iid, IID_IUnknown) ||
        ::IsEqualIID(iid, IID_ITfEditSession)) {
      *object = static_cast<ITfEditSession*>(this);
      AddRef();
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return DoAddRef(); }
  STDMETHODIMP_(ULONG) Release() override { return DoRelease(); }

  STDMETHODIMP DoEditSession(TfEditCookie cookie) override {
    ITfInsertAtSelection* insert = nullptr;
    HRESULT hr = context_->QueryInterface(IID_ITfInsertAtSelection,
                                          reinterpret_cast<void**>(&insert));
    if (FAILED(hr)) {
      return hr;
    }
    ITfRange* range = nullptr;
    hr = insert->InsertTextAtSelection(cookie, 0, text_.data(),
                                       static_cast<LONG>(text_.size()), &range);
    insert->Release();
    if (FAILED(hr) || range == nullptr) {
      return hr;
    }
    range->Collapse(cookie, TF_ANCHOR_END);
    TF_SELECTION selection = {};
    selection.range = range;
    selection.style.ase = TF_AE_NONE;
    selection.style.fInterimChar = FALSE;
    hr = context_->SetSelection(cookie, 1, &selection);
    range->Release();
    return hr;
  }

 private:
  ITfContext* context_;
  std::wstring text_;
};

// The input-mode button: the taskbar input indicator shows its icon, and a
// click on it opens a menu with the settings program.
class InputModeButton final : public ITfLangBarItemButton,
                              public ITfSource,
                              public RefCounted<InputModeButton> {
 public:
  InputModeButton() : settings_allowed_(!IsInAppContainer()) {}
  ~InputModeButton() override {
    if (sink_ != nullptr) sink_->Release();
  }

  STDMETHODIMP QueryInterface(REFIID iid, void** object) override {
    if (object == nullptr) {
      return E_INVALIDARG;
    }
    *object = nullptr;
    if (::IsEqualIID(iid, IID_IUnknown) ||
        ::IsEqualIID(iid, IID_ITfLangBarItem) ||
        ::IsEqualIID(iid, IID_ITfLangBarItemButton)) {
      *object = static_cast<ITfLangBarItemButton*>(this);
    } else if (::IsEqualIID(iid, IID_ITfSource)) {
      *object = static_cast<ITfSource*>(this);
    } else {
      return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return DoAddRef(); }
  STDMETHODIMP_(ULONG) Release() override { return DoRelease(); }

  // ITfLangBarItem
  STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* info) override {
    if (info == nullptr) {
      return E_INVALIDARG;
    }
    *info = {};
    info->clsidService = TsfProfile::GetTextServiceGuid();
    info->guidItem = GUID_LBI_INPUTMODE;
    info->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
    info->ulSort = 0;
    wcscpy_s(info->szDescription, kDescription);
    return S_OK;
  }
  STDMETHODIMP GetStatus(DWORD* status) override {
    if (status == nullptr) {
      return E_INVALIDARG;
    }
    *status = 0;
    return S_OK;
  }
  STDMETHODIMP Show(BOOL show) override { return S_OK; }
  STDMETHODIMP GetTooltipString(BSTR* tooltip) override {
    if (tooltip == nullptr) {
      return E_INVALIDARG;
    }
    *tooltip = ::SysAllocString(kDescription);
    return *tooltip != nullptr ? S_OK : E_OUTOFMEMORY;
  }

  // ITfLangBarItemButton
  STDMETHODIMP OnClick(TfLBIClick click, POINT point,
                       const RECT* area) override {
    HMENU menu = ::CreatePopupMenu();
    if (menu == nullptr) {
      return E_OUTOFMEMORY;
    }
    ::AppendMenuW(menu, MF_STRING | (settings_allowed_ ? 0 : MF_GRAYED),
                  kSettingsMenuId, kSettingsMenuText);
    // TPM_NONOTIFY: the window the menu is attached to must not see it.
    const UINT selected = static_cast<UINT>(::TrackPopupMenu(
        menu,
        TPM_NONOTIFY | TPM_RETURNCMD | TPM_LEFTALIGN | TPM_BOTTOMALIGN |
            TPM_LEFTBUTTON | TPM_RIGHTBUTTON,
        point.x, point.y, 0, ::GetFocus(), nullptr));
    ::DestroyMenu(menu);
    return OnMenuSelect(selected);
  }
  STDMETHODIMP InitMenu(ITfMenu* menu) override {
    if (menu == nullptr) {
      return E_INVALIDARG;
    }
    return menu->AddMenuItem(
        kSettingsMenuId, settings_allowed_ ? 0 : TF_LBMENUF_GRAYED, nullptr,
        nullptr, kSettingsMenuText,
        static_cast<ULONG>(wcslen(kSettingsMenuText)), nullptr);
  }
  STDMETHODIMP OnMenuSelect(UINT id) override {
    if (id == kSettingsMenuId && settings_allowed_) {
      LaunchSettings();
    }
    return S_OK;
  }
  STDMETHODIMP GetIcon(HICON* icon) override {
    if (icon == nullptr) {
      return E_INVALIDARG;
    }
    const int size = ::GetSystemMetrics(SM_CXSMICON);
    *icon = TextIcon::CreateMonochromeIcon(size, size, "\xE2\x8D\xBA",  // ⍺
                                           "Segoe UI Symbol", TextColor());
    return *icon != nullptr ? S_OK : E_FAIL;
  }
  STDMETHODIMP GetText(BSTR* text) override {
    if (text == nullptr) {
      return E_INVALIDARG;
    }
    *text = ::SysAllocString(L"APL");
    return *text != nullptr ? S_OK : E_OUTOFMEMORY;
  }

  // ITfSource
  STDMETHODIMP AdviseSink(REFIID iid, IUnknown* unknown,
                          DWORD* cookie) override {
    if (!::IsEqualIID(iid, IID_ITfLangBarItemSink)) {
      return CONNECT_E_CANNOTCONNECT;
    }
    if (sink_ != nullptr) {
      return CONNECT_E_ADVISELIMIT;
    }
    if (unknown == nullptr || cookie == nullptr ||
        FAILED(unknown->QueryInterface(IID_ITfLangBarItemSink,
                                       reinterpret_cast<void**>(&sink_)))) {
      sink_ = nullptr;
      return E_INVALIDARG;
    }
    *cookie = kLangBarCookie;
    return S_OK;
  }
  STDMETHODIMP UnadviseSink(DWORD cookie) override {
    if (cookie != kLangBarCookie || sink_ == nullptr) {
      return CONNECT_E_NOCONNECTION;
    }
    sink_->Release();
    sink_ = nullptr;
    return S_OK;
  }

 private:
  // Black on a light taskbar, white on a dark one.
  static COLORREF TextColor() {
    DWORD light = 1;
    DWORD size = sizeof(light);
    ::RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light != 0 ? RGB(0, 0, 0) : RGB(255, 255, 255);
  }

  const bool settings_allowed_;
  ITfLangBarItemSink* sink_ = nullptr;
};

// Alt chords as preserved keys. TSF does not pass keys pressed with Alt to
// the key event sink: not a plain Alt (WM_SYSKEYDOWN), which Left Alt always
// is and Right Alt is on a layout without AltGr, and not on a layout with
// AltGr either, where Windows adds a fake Left Ctrl to Right Alt (seen on
// Windows 11 26300). TSF does match such chords against preserved keys. For
// each Alt key that is an APL shift key, each chord the APL layout has a
// glyph for is reserved, with and without Shift, and for Right Alt with the
// fake Left Ctrl on a layout with AltGr.
constexpr GUID kPreservedKeyBase = {
    0x5a1c0000,
    0x7d1e,
    0x4a52,
    {0x9b, 0x41, 0x3e, 0x0d, 0x6c, 0x55, 0xa9, 0x11}};

struct PreservedChord {
  GUID guid;
  TF_PRESERVEDKEY key;
  uint16_t scan_code;
  uint32_t alt;  // apl::kLeftAlt or apl::kRightAlt.
  bool shift;
};

class AplTextService final : public ITfTextInputProcessorEx,
                             public ITfKeyEventSink,
                             public ITfThreadMgrEventSink,
                             public ITfThreadFocusSink,
                             public RefCounted<AplTextService> {
 public:
  AplTextService() : settings_file_(apl::DefaultSettingsPath()) {}

  // IUnknown
  STDMETHODIMP QueryInterface(REFIID iid, void** object) override {
    if (object == nullptr) {
      return E_INVALIDARG;
    }
    *object = nullptr;
    if (::IsEqualIID(iid, IID_IUnknown) ||
        ::IsEqualIID(iid, IID_ITfTextInputProcessor) ||
        ::IsEqualIID(iid, IID_ITfTextInputProcessorEx)) {
      *object = static_cast<ITfTextInputProcessorEx*>(this);
    } else if (::IsEqualIID(iid, IID_ITfKeyEventSink)) {
      *object = static_cast<ITfKeyEventSink*>(this);
    } else if (::IsEqualIID(iid, IID_ITfThreadMgrEventSink)) {
      *object = static_cast<ITfThreadMgrEventSink*>(this);
    } else if (::IsEqualIID(iid, IID_ITfThreadFocusSink)) {
      *object = static_cast<ITfThreadFocusSink*>(this);
    } else {
      return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return DoAddRef(); }
  STDMETHODIMP_(ULONG) Release() override { return DoRelease(); }

  // ITfTextInputProcessor(Ex)
  STDMETHODIMP Activate(ITfThreadMgr* thread_mgr,
                        TfClientId client_id) override {
    return ActivateEx(thread_mgr, client_id, 0);
  }
  STDMETHODIMP ActivateEx(ITfThreadMgr* thread_mgr, TfClientId client_id,
                          DWORD flags) override {
    if (thread_mgr == nullptr) {
      return E_INVALIDARG;
    }
    thread_mgr_ = thread_mgr;
    thread_mgr_->AddRef();
    client_id_ = client_id;
    // No windows on the secure desktop (e.g. a UAC prompt). A sandboxed
    // application cannot start the settings program, and may not be able to
    // read the settings either, which is not an error to report.
    may_report_error_ =
        (flags & TF_TMAE_SECUREMODE) == 0 && !IsInAppContainer();

    ITfKeystrokeMgr* keystroke_mgr = nullptr;
    HRESULT hr = thread_mgr_->QueryInterface(
        IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_mgr));
    if (SUCCEEDED(hr)) {
      hr = keystroke_mgr->AdviseKeyEventSink(
          client_id_, static_cast<ITfKeyEventSink*>(this), TRUE);
      keystroke_mgr->Release();
    }
    if (FAILED(hr)) {
      Deactivate();
      return hr;
    }
    ITfSource* source = nullptr;
    if (SUCCEEDED(thread_mgr_->QueryInterface(
            IID_ITfSource, reinterpret_cast<void**>(&source)))) {
      source->AdviseSink(IID_ITfThreadMgrEventSink,
                         static_cast<ITfThreadMgrEventSink*>(this),
                         &thread_mgr_cookie_);
      source->AdviseSink(IID_ITfThreadFocusSink,
                         static_cast<ITfThreadFocusSink*>(this),
                         &thread_focus_cookie_);
      source->Release();
    }
    ITfLangBarItemMgr* item_mgr = nullptr;
    if (SUCCEEDED(thread_mgr_->QueryInterface(
            IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&item_mgr)))) {
      button_ = new InputModeButton();
      if (FAILED(item_mgr->AddItem(button_))) {
        button_->Release();
        button_ = nullptr;
      }
      item_mgr->Release();
    }
    Reload(/*force=*/true);
    Log(L"activate flags=%08lx appcontainer=%d settings=%s hkl=%p altgr=%d",
        flags, IsInAppContainer(), settings_file_.path().c_str(), hkl_,
        layout_has_altgr_);
    return S_OK;
  }
  STDMETHODIMP Deactivate() override {
    if (thread_mgr_ != nullptr) {
      UnpreserveKeys();
      ITfKeystrokeMgr* keystroke_mgr = nullptr;
      if (SUCCEEDED(thread_mgr_->QueryInterface(
              IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_mgr)))) {
        keystroke_mgr->UnadviseKeyEventSink(client_id_);
        keystroke_mgr->Release();
      }
      ITfSource* source = nullptr;
      if (SUCCEEDED(thread_mgr_->QueryInterface(
              IID_ITfSource, reinterpret_cast<void**>(&source)))) {
        if (thread_mgr_cookie_ != TF_INVALID_COOKIE) {
          source->UnadviseSink(thread_mgr_cookie_);
        }
        if (thread_focus_cookie_ != TF_INVALID_COOKIE) {
          source->UnadviseSink(thread_focus_cookie_);
        }
        source->Release();
      }
      thread_mgr_cookie_ = TF_INVALID_COOKIE;
      thread_focus_cookie_ = TF_INVALID_COOKIE;
      if (button_ != nullptr) {
        ITfLangBarItemMgr* item_mgr = nullptr;
        if (SUCCEEDED(thread_mgr_->QueryInterface(
                IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&item_mgr)))) {
          item_mgr->RemoveItem(button_);
          item_mgr->Release();
        }
        button_->Release();
        button_ = nullptr;
      }
      thread_mgr_->Release();
      thread_mgr_ = nullptr;
    }
    client_id_ = TF_CLIENTID_NULL;
    core_.Reset();
    return S_OK;
  }

  // ITfKeyEventSink
  STDMETHODIMP OnSetFocus(BOOL foreground) override {
    if (foreground) {
      Reload(/*force=*/false);
    }
    return S_OK;
  }
  STDMETHODIMP OnTestKeyDown(ITfContext* context, WPARAM wparam, LPARAM lparam,
                             BOOL* eaten) override {
    if (eaten == nullptr) {
      return E_INVALIDARG;
    }
    *eaten = IsCapsLockShiftKey(context, wparam) ||
             Decide(context, wparam, lparam).has_value();
    return S_OK;
  }
  STDMETHODIMP OnKeyDown(ITfContext* context, WPARAM wparam, LPARAM lparam,
                         BOOL* eaten) override {
    if (eaten == nullptr) {
      return E_INVALIDARG;
    }
    if (IsCapsLockShiftKey(context, wparam)) {
      KeepCapsLockState(lparam);
      *eaten = TRUE;
      return S_OK;
    }
    const std::optional<std::wstring> text = Decide(context, wparam, lparam);
    *eaten = text.has_value();
    if (text.has_value()) {
      // The chord is swallowed even if inserting fails: letting e.g. Ctrl+R
      // through to the application would be worse.
      Commit(context, *text);
    }
    return S_OK;
  }
  STDMETHODIMP OnTestKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) override {
    if (eaten != nullptr) *eaten = FALSE;
    return S_OK;
  }
  STDMETHODIMP OnKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) override {
    if (eaten != nullptr) *eaten = FALSE;
    return S_OK;
  }
  STDMETHODIMP OnPreservedKey(ITfContext* context, REFGUID guid,
                              BOOL* eaten) override {
    if (eaten == nullptr) {
      return E_INVALIDARG;
    }
    *eaten = FALSE;
    if (context == nullptr || IsDisabledContext(context)) {
      return S_OK;
    }
    for (const PreservedChord& chord : preserved_) {
      if (!::IsEqualGUID(guid, chord.guid)) {
        continue;
      }
      const std::optional<std::string_view> code =
          dom_code::FromWinScanCode(chord.scan_code);
      const apl::KeyInput input{
          .code = code.value_or(""),
          .modifiers = chord.alt | (chord.shift ? apl::kShift : 0u)};
      const apl::Action action = core_.HandleKey(input);
      if (action.kind == apl::Action::Kind::kCommit) {
        Commit(context, Utf8ToWide(action.text));
        *eaten = TRUE;
      }
      break;
    }
    return S_OK;
  }

  // ITfThreadMgrEventSink
  STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
  STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
  STDMETHODIMP OnSetFocus(ITfDocumentMgr* focus,
                          ITfDocumentMgr* previous) override {
    Reload(/*force=*/false);
    return S_OK;
  }
  STDMETHODIMP OnPushContext(ITfContext*) override { return S_OK; }
  STDMETHODIMP OnPopContext(ITfContext*) override { return S_OK; }

  // ITfThreadFocusSink
  STDMETHODIMP OnSetThreadFocus() override {
    Reload(/*force=*/false);
    return S_OK;
  }
  STDMETHODIMP OnKillThreadFocus() override { return S_OK; }

 private:
  // Reads the settings file again if it changed, and follows a change of the
  // keyboard layout.
  void Reload(bool force) {
    bool changed = settings_file_.ReloadIfChanged() || force;
    if (!settings_file_.TakeError().empty() && may_report_error_) {
      // Every application that finds the error does this. The settings program
      // shows it only once.
      LaunchSettings(L"--report-error");
    }
    if (changed) {
      apl::Settings s = settings_file_.settings();
      // The Windows key is not an APL shift key here, even if the file asks
      // for it: Windows keeps too many of its chords for itself.
      s.shift_meta = false;
      core_.SetSettings(s);
      Log(L"settings layout=%S right_ctrl=%d right_alt=%d left_ctrl=%d "
          L"left_alt=%d caps_lock=%d",
          s.layout.c_str(), s.shift_right_ctrl, s.shift_right_alt,
          s.shift_left_ctrl, s.shift_left_alt, s.shift_caps_lock);
    }
    changed = UpdateLayout() || changed;
    if (changed) {
      UpdatePreservedKeys();
    }
  }

  // Returns true if the keyboard layout changed.
  bool UpdateLayout() {
    const HKL hkl = ::GetKeyboardLayout(0);
    if (hkl == hkl_) {
      return false;
    }
    hkl_ = hkl;
    layout_has_altgr_ = LayoutHasAltGr(hkl);
    return true;
  }

  // True for a press of Caps Lock while it is an APL shift key. Not where
  // the shift keys are off (e.g. a password field): there it locks as usual.
  bool IsCapsLockShiftKey(ITfContext* context, WPARAM wparam) {
    return LOWORD(wparam) == VK_CAPITAL && context != nullptr &&
           core_.enabled() && core_.settings().shift_caps_lock &&
           !IsDisabledContext(context);
  }

  // Caps Lock as an APL shift key must not lock capitals as well. Windows
  // has flipped the lock before the press gets here, and a text service
  // cannot stop that, so the key is pressed again to flip the lock back.
  void KeepCapsLockState(LPARAM lparam) {
    constexpr LPARAM kWasDown = LPARAM{1} << 30;
    if (lparam & kWasDown) {
      return;  // Auto-repeat, which does not flip the lock.
    }
    // The injected press comes here too. It is known by its extra info, and
    // by having been sent a moment ago in case the host does not pass the
    // extra info on: answering it with another press would never end.
    const ULONGLONG now = ::GetTickCount64();
    const bool injected =
        static_cast<ULONG_PTR>(::GetMessageExtraInfo()) == kInjectedCapsLock ||
        (caps_lock_injected_at_ != 0 &&
         now - caps_lock_injected_at_ < kInjectedCapsLockTimeoutMs);
    caps_lock_injected_at_ = 0;
    if (injected) {
      return;
    }
    if (PressCapsLockAgain()) {
      caps_lock_injected_at_ = now;
    } else {
      Log(L"caps lock: SendInput failed error=%lu", ::GetLastError());
    }
  }

  // What to insert for this key press, or nullopt to leave it alone.
  std::optional<std::wstring> Decide(ITfContext* context, WPARAM wparam,
                                     LPARAM lparam) {
    if (context == nullptr || !core_.enabled() || IsDisabledContext(context)) {
      return std::nullopt;
    }
    if (UpdateLayout()) {
      UpdatePreservedKeys();
    }
    const UINT vk = LOWORD(wparam);
    uint16_t scan_code = ScanCodeFromLParam(static_cast<uint32_t>(lparam));
    if ((scan_code & 0xFF) == 0) {
      // Injected input may carry no scan code.
      scan_code = static_cast<uint16_t>(
          ::MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC_EX, hkl_));
    }
    apl::KeyInput input;
    if (!TranslateKey(vk, scan_code, CurrentModifierKeys(), layout_has_altgr_,
                      &input)) {
      return std::nullopt;
    }
    const apl::Action action = core_.HandleKey(input);
    if (action.kind != apl::Action::Kind::kCommit) {
      return std::nullopt;
    }
    return Utf8ToWide(action.text);
  }

  void Commit(ITfContext* context, const std::wstring& text) {
    InsertTextSession* session = new InsertTextSession(context, text);
    HRESULT session_result = E_FAIL;
    context->RequestEditSession(client_id_, session,
                                TF_ES_SYNC | TF_ES_READWRITE, &session_result);
    session->Release();
  }

  void UpdatePreservedKeys() {
    UnpreserveKeys();
    const apl::Settings& settings = core_.settings();
    if (thread_mgr_ == nullptr ||
        !(settings.shift_right_alt || settings.shift_left_alt) ||
        settings.layout.empty()) {
      return;
    }
    const apl::Layout* layout = apl::Layout::Get(settings.layout);
    ITfKeystrokeMgr* keystroke_mgr = nullptr;
    if (layout == nullptr ||
        FAILED(thread_mgr_->QueryInterface(
            IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_mgr)))) {
      return;
    }
    for (uint16_t scan_code = 0x02; scan_code <= 0x56; ++scan_code) {
      const std::optional<std::string_view> code =
          dom_code::FromWinScanCode(scan_code);
      const UINT vk = ::MapVirtualKeyExW(scan_code, MAPVK_VSC_TO_VK, hkl_);
      if (!code.has_value() || vk == 0) {
        continue;
      }
      for (const bool left : {false, true}) {
        if (!(left ? settings.shift_left_alt : settings.shift_right_alt)) {
          continue;
        }
        for (const bool shift : {false, true}) {
          const apl::Layout::Level level =
              shift ? apl::Layout::Level::kAplShift : apl::Layout::Level::kApl;
          if (!layout->Lookup(*code, level).has_value()) {
            continue;
          }
          PreservedChord chord;
          chord.guid = kPreservedKeyBase;
          chord.guid.Data1 += scan_code * 4 + (left ? 2 : 0) + (shift ? 1 : 0);
          chord.key.uVKey = vk;
          chord.key.uModifiers =
              (left ? TF_MOD_LALT
                    : TF_MOD_RALT | (layout_has_altgr_ ? TF_MOD_LCONTROL : 0)) |
              (shift ? TF_MOD_SHIFT : 0);
          chord.scan_code = scan_code;
          chord.alt = left ? apl::kLeftAlt : apl::kRightAlt;
          chord.shift = shift;
          if (SUCCEEDED(keystroke_mgr->PreserveKey(client_id_, chord.guid,
                                                   &chord.key, nullptr, 0))) {
            preserved_.push_back(chord);
          }
        }
      }
    }
    keystroke_mgr->Release();
    Log(L"preserved %d Alt chords", static_cast<int>(preserved_.size()));
  }

  void UnpreserveKeys() {
    if (preserved_.empty() || thread_mgr_ == nullptr) {
      preserved_.clear();
      return;
    }
    ITfKeystrokeMgr* keystroke_mgr = nullptr;
    if (SUCCEEDED(thread_mgr_->QueryInterface(
            IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_mgr)))) {
      for (PreservedChord& chord : preserved_) {
        keystroke_mgr->UnpreserveKey(chord.guid, &chord.key);
      }
      keystroke_mgr->Release();
    }
    preserved_.clear();
  }

  ITfThreadMgr* thread_mgr_ = nullptr;
  TfClientId client_id_ = TF_CLIENTID_NULL;
  DWORD thread_mgr_cookie_ = TF_INVALID_COOKIE;
  DWORD thread_focus_cookie_ = TF_INVALID_COOKIE;
  InputModeButton* button_ = nullptr;
  bool may_report_error_ = false;
  apl::SettingsFile settings_file_;
  // When PressCapsLockAgain() last succeeded (GetTickCount64), or 0 once its
  // press has come back.
  ULONGLONG caps_lock_injected_at_ = 0;
  apl::Core core_;
  HKL hkl_ = nullptr;
  bool layout_has_altgr_ = false;
  std::vector<PreservedChord> preserved_;
};

class AplClassFactory final : public IClassFactory {
 public:
  STDMETHODIMP QueryInterface(REFIID iid, void** object) override {
    if (object == nullptr) {
      return E_INVALIDARG;
    }
    if (::IsEqualIID(iid, IID_IUnknown) ||
        ::IsEqualIID(iid, IID_IClassFactory)) {
      *object = static_cast<IClassFactory*>(this);
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }
  // A static object: never deleted.
  STDMETHODIMP_(ULONG) AddRef() override { return 2; }
  STDMETHODIMP_(ULONG) Release() override { return 1; }
  STDMETHODIMP CreateInstance(IUnknown* outer, REFIID iid,
                              void** object) override {
    if (object == nullptr) {
      return E_INVALIDARG;
    }
    *object = nullptr;
    if (outer != nullptr) {
      return CLASS_E_NOAGGREGATION;
    }
    AplTextService* service = new AplTextService();
    const HRESULT hr = service->QueryInterface(iid, object);
    service->Release();
    return hr;
  }
  STDMETHODIMP LockServer(BOOL lock) override {
    if (lock) {
      ++g_lock_count;
    } else {
      --g_lock_count;
    }
    return S_OK;
  }
};

AplClassFactory g_class_factory;

}  // namespace
}  // namespace aplime
}  // namespace win32
}  // namespace mozc

STDAPI DllGetClassObject(REFCLSID class_id, REFIID iid, void** object) {
  if (object == nullptr) {
    return E_INVALIDARG;
  }
  *object = nullptr;
  if (!::IsEqualGUID(class_id,
                     mozc::win32::TsfProfile::GetTextServiceGuid())) {
    return CLASS_E_CLASSNOTAVAILABLE;
  }
  return mozc::win32::aplime::g_class_factory.QueryInterface(iid, object);
}

// Never unload: the APL core keeps its layouts for the whole process.
STDAPI DllCanUnloadNow() { return S_FALSE; }

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
    mozc::win32::aplime::g_module = instance;
  }
  return TRUE;
}
