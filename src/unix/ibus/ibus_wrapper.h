// Copyright 2010-2021, Google Inc.
// Copyright 2026, Dyalog Ltd.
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

#ifndef MOZC_UNIX_IBUS_IBUS_WRAPPER_H_
#define MOZC_UNIX_IBUS_IBUS_WRAPPER_H_

#include <ibus.h>

#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace mozc {
namespace ibus {

class GobjectWrapper {
 public:
  explicit GobjectWrapper() = default;
  virtual ~GobjectWrapper() = default;
  virtual GObject* GetGobject() = 0;

  void Unref();
  void RefSink();

  // https://docs.gtk.org/gobject/method.Object.get_data.html
  template <typename T>
  const T* GetData(std::string_view key) {
    void* data = g_object_get_data(GetGobject(), key.data());
    return reinterpret_cast<const T*>(data);
  }

  template <typename T>
  void SetData(std::string_view key, const T& data) {
    g_object_set_data(GetGobject(), key.data(),
                      reinterpret_cast<void*>(const_cast<T*>(&data)));
  }

  template <typename C, typename D>
  ulong SignalConnect(std::string_view signal, C callback, D* user_data) {
    GObject* obj = GetGobject();
    if (obj == nullptr) {
      return 0;
    }
    return g_signal_connect(obj, signal.data(),
                            reinterpret_cast<GCallback>(callback),
                            reinterpret_cast<gpointer>(user_data));
  }

  void SignalHandlerDisconnect(ulong id);
};

class GsettingsWrapper : public GobjectWrapper {
 public:
  explicit GsettingsWrapper(GSettings* settings);
  explicit GsettingsWrapper(std::string_view schema_name);
  virtual ~GsettingsWrapper() = default;

  GObject* GetGobject() override;
  GSettings* GetGsettings();

  bool IsInitialized();

  using Variant = std::variant<bool, std::string>;
  Variant GetVariant(std::string_view key);

 private:
  GSettings* settings_;  // Does not take the ownership.
};

class IbusPropertyWrapper : public GobjectWrapper {
 public:
  explicit IbusPropertyWrapper(IBusProperty* property);
  virtual ~IbusPropertyWrapper() = default;

  IbusPropertyWrapper(std::string_view key, IBusPropType type,
                      std::string_view label, std::string_view icon,
                      IBusPropState state, IBusPropList* prop_list);

  GObject* GetGobject() override;

  void Initialize(std::string_view key, IBusPropType type,
                  std::string_view label, std::string_view icon,
                  IBusPropState state, IBusPropList* prop_list);

  IBusProperty* GetProperty();

  bool IsInitialized();

  std::string_view GetKey();
  IbusPropertyWrapper GetSubProp(uint index);

  void SetIcon(std::string_view icon);
  void SetLabel(std::string_view label);
  void SetSymbol(std::string_view symbol);
  void SetState(IBusPropState state);

 private:
  IBusProperty* property_;  // Does not take the ownership.
};

class IbusPropListWrapper : public GobjectWrapper {
 public:
  IbusPropListWrapper();
  virtual ~IbusPropListWrapper() = default;

  GObject* GetGobject() override;

  IBusPropList* GetPropList();

  void Append(IbusPropertyWrapper* property);

 private:
  IBusPropList* prop_list_;  // Does not take the ownership.
};

class IbusTextWrapper {
 public:
  explicit IbusTextWrapper(IBusText* text);
  explicit IbusTextWrapper(std::string_view text);
  ~IbusTextWrapper() = default;

  IBusText* GetText();
  bool IsInitialized();

  // `end_index` is `int` by following the base function.
  // https://ibus.github.io/docs/ibus-1.5/IBusText.html#ibus-text-append-attribute
  void AppendAttribute(uint type, uint value, uint start_index, int end_index);

 private:
  IBusText* text_;  // Does not take the ownership.
};

class IbusLookupTableWrapper {
 public:
  IbusLookupTableWrapper(size_t page_size, int cursor_pos, bool cursor_visible);
  ~IbusLookupTableWrapper() = default;

  IBusLookupTable* GetLookupTable();

  void AppendCandidate(std::string_view candidate);
  void AppendLabel(std::string_view label);

  // https://ibus.github.io/docs/ibus-1.5/ibus-ibustypes.html#IBusOrientation-enum
  // IBUS_ORIENTATION_HORIZONTAL = 0,
  // IBUS_ORIENTATION_VERTICAL   = 1,
  // IBUS_ORIENTATION_SYSTEM     = 2,
  void SetOrientation(IBusOrientation orientation);

 private:
  IBusLookupTable* table_;  // Does not take the ownership.
};

class IbusEngineWrapper {
 public:
  explicit IbusEngineWrapper(IBusEngine* engine);
  ~IbusEngineWrapper() = default;

  IBusEngine* GetEngine();

  std::string_view GetName();

  void GetContentType(uint* purpose, uint* hints);

  // Returns true if the current input context has IBUS_INPUT_HINT_PRIVATE, i.e.
  // the focused input field expects the IME not to update any personalized data
  // with the user's input (e.g. a field in a browser's private browsing mode).
  // Always returns false when built against IBus < 1.5.26, where
  // IBUS_INPUT_HINT_PRIVATE is not available.
  bool HasPrivateInputHint();

  void CommitText(std::string_view text);

  void UpdatePreeditTextWithMode(IbusTextWrapper* text, int cursor);
  void ClearPreeditText();
  void HidePreeditText();

  void RegisterProperties(IbusPropListWrapper* properties);
  void UpdateProperty(IbusPropertyWrapper* property);

  void EnableSurroundingText();
  std::string_view GetSurroundingText(uint* cursor_pos, uint* anchor_pos);
  void DeleteSurroundingText(int offset, uint size);

  uint GetCapabilities();
  bool CheckCapabilities(uint capabilities);

  struct Rectangle {
    int x;
    int y;
    int width;
    int height;
  };
  Rectangle GetCursorArea();

  void ShowLookupTable();
  void HideLookupTable();
  void UpdateLookupTable(IbusLookupTableWrapper* table);

  void ShowAuxiliaryText();
  void HideAuxiliaryText();
  void UpdateAuxiliaryText(std::string_view auxiliary_text);

 private:
  IBusEngine* engine_;  // Does not take the ownership.
};

class IbusComponentWrapper : public GobjectWrapper {
 public:
  IbusComponentWrapper(std::string_view name, std::string_view description,
                       std::string_view version, std::string_view license,
                       std::string_view author, std::string_view homepage,
                       std::string_view command_line,
                       std::string_view textdomain);
  ~IbusComponentWrapper() = default;

  GObject* GetGobject() override;

  IBusComponent* GetComponent();

  void AddEngine(std::string_view name, std::string_view longname,
                 std::string_view description, std::string_view language,
                 std::string_view license, std::string_view author,
                 std::string_view icon, std::string_view layout);

  std::vector<std::string_view> GetEngineNames();

 private:
  IBusComponent* component_;  // Does not take the ownership.
};

class IbusBusWrapper : public GobjectWrapper {
 public:
  IbusBusWrapper();
  ~IbusBusWrapper() = default;

  GObject* GetGobject() override;
  IBusBus* GetBus();

  void AddEngines(const std::vector<std::string_view> engine_names,
                  GType type);
  void RequestName(std::string_view name);
  void RegisterComponent(IbusComponentWrapper* component);

 private:
  IBusBus* bus_;  // Does not take the ownership.
};

class IbusWrapper {
 public:
  static void Init();
  static void Main();
  static void Quit();
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_IBUS_WRAPPER_H_
