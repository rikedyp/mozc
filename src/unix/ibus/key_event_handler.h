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

#ifndef MOZC_UNIX_IBUS_KEY_EVENT_HANDLER_H_
#define MOZC_UNIX_IBUS_KEY_EVENT_HANDLER_H_

#include <cstdint>
#include <memory>
#include <set>

#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/ibus/key_translator.h"

namespace mozc {
namespace ibus {

class KeyEventHandler {
 public:
  KeyEventHandler();
  KeyEventHandler(const KeyEventHandler&) = delete;
  KeyEventHandler& operator=(const KeyEventHandler&) = delete;

  // Converts a key event came from ibus to commands::KeyEvent. This is a
  // stateful method. It stores modifier keys states since ibus doesn't send
  // an enough information about the modifier keys.
  bool GetKeyEvent(uint keyval, uint keycode, uint modifiers,
                   config::Config::PreeditMethod preedit_method,
                   bool layout_is_jp, commands::KeyEvent* key);

  // Clears states.
  void Clear();

  // Which keys act as the APL shift, from Config.apl_config. All false means
  // APL shifting input is off.
  struct AplShiftKeys {
    bool altgr = false;       // The Right Alt key.
    bool left_ctrl = false;
    bool right_ctrl = false;
    bool meta = false;        // The Super (Windows) key, either side.
  };
  void SetAplShiftKeys(const AplShiftKeys& keys) { apl_shift_keys_ = keys; }

  // APL shifting input. Call this for every key event, before GetKeyEvent.
  //
  // The APL shift keys are tracked by their physical position, so that Right
  // Alt works whether the layout makes it Alt (Mod1) or AltGr (Mod5), and so
  // that the left and right keys can be told apart.
  //
  // Returns true and fills |key| when the event is a key press made while an
  // enabled APL shift key is held. |key| then has the physical key and the
  // modifiers: the generic CTRL / ALT / META bits with the side bits of the
  // keys that are held, and SHIFT if Shift is held. It has no key_code,
  // because the layout's character for the chord is irrelevant (and is often
  // not ASCII). The server decides whether the chord types a glyph; when it
  // does not consume the event, pass the event to GetKeyEvent as usual.
  //
  // Returns false for every other event: the modifier keys themselves, key
  // releases, chords that are not made with an enabled APL shift key, and
  // chords that also hold another of Ctrl, Alt or Meta (shortcuts).
  bool GetAplShiftKeyEvent(uint keyval, uint keycode, uint modifiers,
                           commands::KeyEvent* key);

  // Forgets which APL shift keys are held. Call this when key events may have
  // been missed, e.g. on focus changes.
  void ClearAplShift();

 private:
  friend class KeyEventHandlerTest;

  // Manages modifier keys. Returns false if it should not be sent to server.
  bool ProcessModifiers(bool is_key_up, uint keyval,
                        commands::KeyEvent* key_event);

  std::unique_ptr<KeyTranslator> key_translator_;
  // Non modifier key is pressed or not after all keys are released.
  bool is_non_modifier_key_pressed_;
  // Currently pressed modifier keys.  It is set of keyval.
  std::set<uint> currently_pressed_modifiers_;
  // Pending modifier keys.
  std::set<commands::KeyEvent::ModifierKey> modifiers_to_be_sent_;
  // Enabled APL shift keys.
  AplShiftKeys apl_shift_keys_;
  // Side-specific modifier keys that are held, as far as we can tell: a set of
  // commands::KeyEvent::ModifierKey side bits (LEFT_CTRL, RIGHT_ALT, ...).
  uint32_t pressed_side_modifiers_ = 0;
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_KEY_EVENT_HANDLER_H_
