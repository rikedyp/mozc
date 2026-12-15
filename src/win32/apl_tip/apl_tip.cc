// Spike C for Windows: an APL-only TSF text service without a Mozc session.
//
// Throwaway spike. The text service resolves APL shift chords in-process with
// //apl (layout + shift resolver) and commits the glyph through TSF. Every
// other key is left to the application, so the keyboard layout underneath
// keeps typing its own characters. There is no client, no IPC, no server, no
// renderer, no preedit, no candidate window, no language bar item and no
// open/close state.
//
// Hard-coded for the spike: layout en-GB, Right Ctrl and AltGr as APL shift
// keys (the AplConfig defaults). Nothing is read from config1.db.
//
// Two debugging aids that a real build would not have:
// - Right Ctrl + F12 commits a diagnostic string: whether the host process is
//   an AppContainer, the keyboard layout underneath, and which candidate
//   settings locations this process can read.
// - If C:\ProgramData\AplImeSpike\ exists, every key is logged to tip.log
//   there (this only works in processes that may write there).

#include <windows.h>

#include <msctf.h>
#include <shlobj.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string>

#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "base/dom_code.h"
#ifndef APL_TIP_NO_PROTO
#include "apl/shift_resolver.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#endif  // APL_TIP_NO_PROTO
#include "win32/base/tsf_profile.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uuid.lib")

namespace {

#ifndef APL_TIP_NO_PROTO
using ::mozc::commands::KeyEvent;
#endif  // APL_TIP_NO_PROTO
using ::mozc::win32::TsfProfile;

constexpr wchar_t kLogDir[] = L"C:\\ProgramData\\AplImeSpike";
constexpr wchar_t kLogFile[] = L"C:\\ProgramData\\AplImeSpike\\tip.log";

std::atomic<LONG> g_lock_count{0};

bool IsDown(int vk) { return (::GetKeyState(vk) & 0x8000) != 0; }

std::wstring Utf8ToWide(absl::string_view utf8) {
  if (utf8.empty()) {
    return std::wstring();
  }
  const int size = ::MultiByteToWideChar(
      CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring wide(size, L'\0');
  ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                        wide.data(), size);
  return wide;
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
  wchar_t buffer[512] = {};
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(buffer, _TRUNCATE, format, args);
  va_end(args);
  const std::wstring line = HostProcessName() + L" " + buffer + L"\r\n";
  HANDLE file = ::CreateFileW(kLogFile, FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return;
  }
  DWORD written = 0;
  ::WriteFile(file, line.data(),
              static_cast<DWORD>(line.size() * sizeof(wchar_t)), &written,
              nullptr);
  ::CloseHandle(file);
}

struct Modifiers {
  bool shift = false;
  bool left_ctrl = false;
  bool right_ctrl = false;
  bool left_alt = false;
  bool right_alt = false;
};

// The whole "core": which glyph, if any, the physical key |scan_code| (with
// 0xE0 in the high byte for extended keys) types with |modifiers| held.
std::optional<absl::string_view> ResolveGlyphForScanCode(
    uint16_t scan_code, const Modifiers& modifiers) {
  static const mozc::apl::Layout* layout = mozc::apl::Layout::Get("en-GB");
  if (layout == nullptr) {
    return std::nullopt;
  }
  const std::optional<absl::string_view> code =
      mozc::dom_code::FromWinScanCode(scan_code);
  if (!code.has_value()) {
    return std::nullopt;
  }
#ifdef APL_TIP_NO_PROTO
  // Size experiment: the same rule as apl::ResolveShiftedGlyph with the
  // default settings (AltGr and Right Ctrl), without the protobuf KeyEvent
  // and AplConfig messages.
  const bool altgr = modifiers.right_alt && !modifiers.left_alt;
  const bool right_ctrl = modifiers.right_ctrl && !modifiers.left_alt &&
                          !modifiers.right_alt;
  if (!altgr && !right_ctrl) {
    return std::nullopt;
  }
  return layout->Lookup(*code, modifiers.shift
                                   ? mozc::apl::Layout::Level::kAplShift
                                   : mozc::apl::Layout::Level::kApl);
#else   // APL_TIP_NO_PROTO
  KeyEvent key;
  key.set_physical_key(*code);
  if (modifiers.shift) {
    key.add_modifier_keys(KeyEvent::SHIFT);
  }
  if (modifiers.left_ctrl || modifiers.right_ctrl) {
    key.add_modifier_keys(KeyEvent::CTRL);
  }
  if (modifiers.left_alt || modifiers.right_alt) {
    key.add_modifier_keys(KeyEvent::ALT);
  }
  if (modifiers.left_ctrl) {
    key.add_modifier_keys(KeyEvent::LEFT_CTRL);
  }
  if (modifiers.right_ctrl) {
    key.add_modifier_keys(KeyEvent::RIGHT_CTRL);
  }
  if (modifiers.left_alt) {
    key.add_modifier_keys(KeyEvent::LEFT_ALT);
  }
  if (modifiers.right_alt) {
    key.add_modifier_keys(KeyEvent::RIGHT_ALT);
  }
  // Hard-coded settings: the AplConfig defaults (AltGr and Right Ctrl).
  mozc::config::Config::AplConfig config;
  config.set_layout("en-GB");
  return mozc::apl::ResolveShiftedGlyph(key, config, *layout);
#endif  // APL_TIP_NO_PROTO
}

// Experiment 1 (AltGr on the US layout). Windows runs a text service for a
// non-East-Asian language on the US layout, where the right Alt is a plain
// Alt, and Alt chords (WM_SYSKEYDOWN) are not offered to ITfKeyEventSink. TSF
// does match them against preserved keys, so Right Alt (+Shift) + every key
// of the main block is registered as a preserved key.
constexpr GUID kPreservedKeyBase = {
    0x5a1c0000,
    0x7d1e,
    0x4a52,
    {0x9b, 0x41, 0x3e, 0x0d, 0x6c, 0x55, 0xa9, 0x10}};

constexpr UINT kPreservedVirtualKeys[] = {
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C',
    'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
    'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    VK_OEM_1, VK_OEM_PLUS, VK_OEM_COMMA, VK_OEM_MINUS, VK_OEM_PERIOD,
    VK_OEM_2, VK_OEM_3, VK_OEM_4, VK_OEM_5, VK_OEM_6, VK_OEM_7, VK_OEM_8,
    VK_OEM_102,
};

// Index = position in kPreservedVirtualKeys * 2 + (1 if Shift).
GUID PreservedKeyGuid(size_t index) {
  GUID guid = kPreservedKeyBase;
  guid.Data1 += static_cast<unsigned long>(index);
  return guid;
}

// Experiment 2 (plain typing on the user's own layout). Returns the character
// this key types on |base| if that differs from what the layout underneath
// (US) types, so that the text service can commit it instead. Keys that agree
// are left alone and reach the application as ordinary key events. Dead keys
// and Ctrl/Alt chords are not handled.
HKL FindBaseLayout() {
  const HKL current = ::GetKeyboardLayout(0);
  HKL layouts[32] = {};
  const int count = ::GetKeyboardLayoutList(32, layouts);
  for (int i = 0; i < count; ++i) {
    if (layouts[i] != current && LOWORD(layouts[i]) == LOWORD(current)) {
      return layouts[i];
    }
  }
  return nullptr;
}

std::wstring BaseLayoutOverride(WPARAM wparam, LPARAM lparam) {
  if (IsDown(VK_CONTROL) || IsDown(VK_MENU) || IsDown(VK_LWIN) ||
      IsDown(VK_RWIN)) {
    return std::wstring();
  }
  const HKL base = FindBaseLayout();
  if (base == nullptr) {
    return std::wstring();
  }
  const UINT scan_code = (lparam >> 16) & 0xFF;
  if (scan_code == 0 || ((lparam >> 24) & 1) != 0) {
    return std::wstring();
  }
  BYTE state[256] = {};
  if (!::GetKeyboardState(state)) {
    return std::wstring();
  }
  constexpr UINT kNoStateChange = 1 << 2;
  wchar_t current_text[8] = {};
  const int current_size =
      ::ToUnicodeEx(LOWORD(wparam), scan_code, state, current_text, 8,
                    kNoStateChange, ::GetKeyboardLayout(0));
  const UINT base_vk = ::MapVirtualKeyExW(scan_code, MAPVK_VSC_TO_VK_EX, base);
  wchar_t base_text[8] = {};
  const int base_size = ::ToUnicodeEx(base_vk, scan_code, state, base_text, 8,
                                      kNoStateChange, base);
  if (base_size < 1 || base_text[0] < 0x20) {
    return std::wstring();
  }
  if (base_size == current_size &&
      wmemcmp(base_text, current_text, base_size) == 0) {
    return std::wstring();
  }
  return std::wstring(base_text, base_size);
}

// Which glyph, if any, this key down types.
std::optional<absl::string_view> ResolveGlyph(WPARAM wparam, LPARAM lparam) {
  switch (LOWORD(wparam)) {
    case VK_SHIFT:
    case VK_CONTROL:
    case VK_MENU:
    case VK_LSHIFT:
    case VK_RSHIFT:
    case VK_LCONTROL:
    case VK_RCONTROL:
    case VK_LMENU:
    case VK_RMENU:
    case VK_LWIN:
    case VK_RWIN:
    case VK_CAPITAL:
    case VK_PACKET:
      return std::nullopt;
    default:
      break;
  }
  const uint16_t scan_code =
      static_cast<uint16_t>(((lparam >> 16) & 0xFF) |
                            (((lparam >> 24) & 1) != 0 ? 0xE000 : 0));
  Modifiers modifiers;
  modifiers.shift = IsDown(VK_SHIFT);
  modifiers.left_ctrl = IsDown(VK_LCONTROL);
  modifiers.right_ctrl = IsDown(VK_RCONTROL);
  modifiers.left_alt = IsDown(VK_LMENU);
  modifiers.right_alt = IsDown(VK_RMENU);
  return ResolveGlyphForScanCode(scan_code, modifiers);
}

bool IsDiagnosticChord(WPARAM wparam) {
  return LOWORD(wparam) == VK_F12 && IsDown(VK_RCONTROL) && !IsDown(VK_MENU) &&
         !IsDown(VK_SHIFT);
}

std::wstring ReadFileResult(const std::wstring& path) {
  HANDLE file = ::CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return L"E" + std::to_wstring(::GetLastError());
  }
  char buffer[16] = {};
  DWORD read = 0;
  const BOOL ok = ::ReadFile(file, buffer, sizeof(buffer), &read, nullptr);
  const DWORD error = ::GetLastError();
  ::CloseHandle(file);
  return ok ? L"ok" + std::to_wstring(read) : L"R" + std::to_wstring(error);
}

std::wstring ReadRegResult(const wchar_t* subkey) {
  HKEY key = nullptr;
  LONG error = ::RegOpenKeyExW(HKEY_CURRENT_USER, subkey, 0, KEY_READ, &key);
  if (error != ERROR_SUCCESS) {
    return L"E" + std::to_wstring(error);
  }
  DWORD value = 0;
  DWORD size = sizeof(value);
  error = ::RegQueryValueExW(key, L"v", nullptr, nullptr,
                             reinterpret_cast<BYTE*>(&value), &size);
  ::RegCloseKey(key);
  return error == ERROR_SUCCESS ? L"ok" : L"Q" + std::to_wstring(error);
}

std::wstring Diagnostics() {
  DWORD is_app_container = 0;
  DWORD integrity_rid = 0;
  HANDLE token = nullptr;
  if (::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) {
    DWORD size = 0;
    ::GetTokenInformation(token, TokenIsAppContainer, &is_app_container,
                          sizeof(is_app_container), &size);
    BYTE buffer[128] = {};
    if (::GetTokenInformation(token, TokenIntegrityLevel, buffer,
                              sizeof(buffer), &size)) {
      const auto* label = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buffer);
      integrity_rid = *::GetSidSubAuthority(
          label->Label.Sid, *::GetSidSubAuthorityCount(label->Label.Sid) - 1);
    }
    ::CloseHandle(token);
  }
  std::wstring low;
  PWSTR low_raw = nullptr;
  if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr,
                                       &low_raw))) {
    low = low_raw;
  }
  ::CoTaskMemFree(low_raw);
  wchar_t profile[MAX_PATH] = {};
  ::GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
  const std::wstring fixed_low =
      std::wstring(profile) + L"\\AppData\\LocalLow\\AplImeSpike\\";
  const std::wstring roaming =
      std::wstring(profile) + L"\\AppData\\Roaming\\AplImeSpike\\";
  wchar_t hkl[32] = {};
  swprintf_s(hkl, L"%llX",
             static_cast<unsigned long long>(
                 reinterpret_cast<ULONG_PTR>(::GetKeyboardLayout(0))));

  std::wstring result = L"[" + HostProcessName();
  result += L" AC=" + std::to_wstring(is_app_container);
  result += L" IL=" + std::to_wstring(integrity_rid);
  result += std::wstring(L" HKL=") + hkl;
  result += L" lowdir=" + (low.empty() ? L"none" : low);
  result += L" LowPlain=" + ReadFileResult(fixed_low + L"plain.txt");
  result += L" LowAap=" + ReadFileResult(fixed_low + L"aap.txt");
  result += L" RoamPlain=" + ReadFileResult(roaming + L"plain.txt");
  result += L" RoamAap=" + ReadFileResult(roaming + L"aap.txt");
  result += L" PdPlain=" +
            ReadFileResult(L"C:\\ProgramData\\AplImeSpikeCfg\\plain.txt");
  result +=
      L" PdAap=" + ReadFileResult(L"C:\\ProgramData\\AplImeSpikeCfg\\aap.txt");
  result += L" Pf=" +
            ReadFileResult(L"C:\\Program Files\\AplImeSpike\\settings.txt");
  result += L" RegPlain=" + ReadRegResult(L"Software\\AplImeSpike\\Plain");
  result += L" RegAap=" + ReadRegResult(L"Software\\AplImeSpike\\Aap");
  result += L"]";
  return result;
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

// Inserts |text| at the selection and puts the caret after it.
class InsertTextSession final : public ITfEditSession {
 public:
  InsertTextSession(ITfContext* context, std::wstring text)
      : context_(context), text_(std::move(text)) {
    context_->AddRef();
  }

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
  STDMETHODIMP_(ULONG) AddRef() override { return ++ref_count_; }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = --ref_count_;
    if (count == 0) {
      delete this;
    }
    return count;
  }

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
  ~InsertTextSession() { context_->Release(); }

  std::atomic<ULONG> ref_count_{1};
  ITfContext* context_;
  std::wstring text_;
};

class AplTextService final : public ITfTextInputProcessorEx,
                             public ITfKeyEventSink {
 public:
  AplTextService() { ++g_lock_count; }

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
    } else {
      return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++ref_count_; }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = --ref_count_;
    if (count == 0) {
      delete this;
    }
    return count;
  }

  // ITfTextInputProcessor(Ex)
  STDMETHODIMP Activate(ITfThreadMgr* thread_mgr, TfClientId client_id) override {
    return ActivateEx(thread_mgr, client_id, 0);
  }
  STDMETHODIMP ActivateEx(ITfThreadMgr* thread_mgr, TfClientId client_id,
                          DWORD flags) override {
    thread_mgr_ = thread_mgr;
    thread_mgr_->AddRef();
    client_id_ = client_id;
    ITfKeystrokeMgr* keystroke_mgr = nullptr;
    HRESULT hr = thread_mgr_->QueryInterface(
        IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_mgr));
    if (SUCCEEDED(hr)) {
      hr = keystroke_mgr->AdviseKeyEventSink(
          client_id_, static_cast<ITfKeyEventSink*>(this), TRUE);
      int preserved = 0;
      for (size_t i = 0; i < std::size(kPreservedVirtualKeys) * 2; ++i) {
        TF_PRESERVEDKEY key = {};
        key.uVKey = kPreservedVirtualKeys[i / 2];
        key.uModifiers = TF_MOD_RALT | ((i % 2) != 0 ? TF_MOD_SHIFT : 0);
        if (SUCCEEDED(keystroke_mgr->PreserveKey(client_id_,
                                                 PreservedKeyGuid(i), &key,
                                                 nullptr, 0))) {
          ++preserved;
        }
      }
      Log(L"preserved %d keys", preserved);
      keystroke_mgr->Release();
    }
    Log(L"ActivateEx flags=%08lx hr=%08lx hkl=%p", flags, hr,
        ::GetKeyboardLayout(0));
    return hr;
  }
  STDMETHODIMP Deactivate() override {
    if (thread_mgr_ != nullptr) {
      ITfKeystrokeMgr* keystroke_mgr = nullptr;
      if (SUCCEEDED(thread_mgr_->QueryInterface(
              IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_mgr)))) {
        keystroke_mgr->UnadviseKeyEventSink(client_id_);
        for (size_t i = 0; i < std::size(kPreservedVirtualKeys) * 2; ++i) {
          TF_PRESERVEDKEY key = {};
          key.uVKey = kPreservedVirtualKeys[i / 2];
          key.uModifiers = TF_MOD_RALT | ((i % 2) != 0 ? TF_MOD_SHIFT : 0);
          keystroke_mgr->UnpreserveKey(PreservedKeyGuid(i), &key);
        }
        keystroke_mgr->Release();
      }
      thread_mgr_->Release();
      thread_mgr_ = nullptr;
    }
    client_id_ = TF_CLIENTID_NULL;
    return S_OK;
  }

  // ITfKeyEventSink
  STDMETHODIMP OnSetFocus(BOOL foreground) override { return S_OK; }
  STDMETHODIMP OnTestKeyDown(ITfContext* context, WPARAM wparam, LPARAM lparam,
                             BOOL* eaten) override {
    if (eaten == nullptr) {
      return E_INVALIDARG;
    }
    *eaten = WouldEat(context, wparam, lparam) ? TRUE : FALSE;
    Log(L"TestKeyDown vk=%02x lparam=%08lx rctrl=%d lctrl=%d ralt=%d lalt=%d "
        L"shift=%d hkl=%p eaten=%d",
        static_cast<unsigned>(wparam), static_cast<unsigned long>(lparam),
        IsDown(VK_RCONTROL), IsDown(VK_LCONTROL), IsDown(VK_RMENU),
        IsDown(VK_LMENU), IsDown(VK_SHIFT), ::GetKeyboardLayout(0), *eaten);
    return S_OK;
  }
  STDMETHODIMP OnKeyDown(ITfContext* context, WPARAM wparam, LPARAM lparam,
                         BOOL* eaten) override {
    if (eaten == nullptr) {
      return E_INVALIDARG;
    }
    *eaten = FALSE;
    if (context == nullptr || IsDisabledContext(context)) {
      return S_OK;
    }
    std::wstring text;
    if (IsDiagnosticChord(wparam)) {
      text = Diagnostics();
    } else if (const std::optional<absl::string_view> glyph =
                   ResolveGlyph(wparam, lparam);
               glyph.has_value()) {
      text = Utf8ToWide(*glyph);
    } else {
      text = BaseLayoutOverride(wparam, lparam);
    }
    if (text.empty()) {
      return S_OK;
    }
    Commit(context, text);
    // Eat the key even if the insertion failed: the chord is ours, and
    // letting e.g. Ctrl+R through to the application would be worse.
    *eaten = TRUE;
    return S_OK;
  }
  STDMETHODIMP OnTestKeyUp(ITfContext* context, WPARAM wparam, LPARAM lparam,
                           BOOL* eaten) override {
    if (eaten != nullptr) {
      *eaten = FALSE;
    }
    return S_OK;
  }
  STDMETHODIMP OnKeyUp(ITfContext* context, WPARAM wparam, LPARAM lparam,
                       BOOL* eaten) override {
    if (eaten != nullptr) {
      *eaten = FALSE;
    }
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
    for (size_t i = 0; i < std::size(kPreservedVirtualKeys) * 2; ++i) {
      if (!::IsEqualGUID(guid, PreservedKeyGuid(i))) {
        continue;
      }
      // The layout underneath is the one that produced the virtual key, so
      // it maps back to the physical key.
      const UINT scan_code = ::MapVirtualKeyExW(
          kPreservedVirtualKeys[i / 2], MAPVK_VK_TO_VSC, ::GetKeyboardLayout(0));
      Modifiers modifiers;
      modifiers.right_alt = true;
      modifiers.shift = (i % 2) != 0;
      const std::optional<absl::string_view> glyph = ResolveGlyphForScanCode(
          static_cast<uint16_t>(scan_code), modifiers);
      Log(L"PreservedKey index=%d vk=%02x scan=%02x glyph=%d",
          static_cast<int>(i), kPreservedVirtualKeys[i / 2], scan_code,
          glyph.has_value());
      if (glyph.has_value()) {
        Commit(context, Utf8ToWide(*glyph));
        *eaten = TRUE;
      }
      return S_OK;
    }
    return S_OK;
  }

 private:
  ~AplTextService() { --g_lock_count; }

  void Commit(ITfContext* context, const std::wstring& text) {
    InsertTextSession* session = new InsertTextSession(context, text);
    HRESULT session_result = E_FAIL;
    const HRESULT hr = context->RequestEditSession(
        client_id_, session, TF_ES_SYNC | TF_ES_READWRITE, &session_result);
    session->Release();
    Log(L"commit len=%d first=U+%04X hr=%08lx session=%08lx",
        static_cast<int>(text.size()), static_cast<unsigned>(text[0]), hr,
        session_result);
  }

  static bool WouldEat(ITfContext* context, WPARAM wparam, LPARAM lparam) {
    if (context == nullptr || IsDisabledContext(context)) {
      return false;
    }
    return IsDiagnosticChord(wparam) ||
           ResolveGlyph(wparam, lparam).has_value() ||
           !BaseLayoutOverride(wparam, lparam).empty();
  }

  std::atomic<ULONG> ref_count_{1};
  ITfThreadMgr* thread_mgr_ = nullptr;
  TfClientId client_id_ = TF_CLIENTID_NULL;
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

STDAPI DllGetClassObject(REFCLSID class_id, REFIID iid, void** object) {
  if (object == nullptr) {
    return E_INVALIDARG;
  }
  *object = nullptr;
  if (!::IsEqualGUID(class_id, TsfProfile::GetTextServiceGuid())) {
    return CLASS_E_CLASSNOTAVAILABLE;
  }
  return g_class_factory.QueryInterface(iid, object);
}

// Never unload: protobuf and absl keep process-lifetime state.
STDAPI DllCanUnloadNow() { return S_FALSE; }

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
  return TRUE;
}
