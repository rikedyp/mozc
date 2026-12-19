// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// Turns IBus key events into the APL core's KeyInput.
//
// IBus reports which modifiers are held (the state mask) but not which side.
// The tracker watches the presses and releases of the modifier keys
// themselves, by their physical position, so that Right Alt works whether the
// layout makes it Alt (Mod1) or AltGr (Mod5), and so that the left and right
// keys can be told apart.

#ifndef MOZC_UNIX_IBUS_APL_KEY_TRACKER_H_
#define MOZC_UNIX_IBUS_APL_KEY_TRACKER_H_

#include <cstdint>

#include "apl/core.h"
#include "unix/ibus/ibus_header.h"

namespace mozc {
namespace ibus {

class AplKeyTracker {
 public:
  // Call for every key event the engine receives. Returns true and fills
  // |input| for the press of a key other than a modifier key. |input| then
  // has the physical key (empty if unknown) and the modifiers: the side bits
  // of the Ctrl, Alt and Meta keys that are held, the "side unknown" bit of
  // a modifier the state reports without a tracked key, kCapsLock while the
  // Caps Lock key is held, and kShift.
  // Returns false for releases and for the modifier keys themselves.
  bool Translate(uint keyval, uint keycode, uint state, apl::KeyInput* input);

  // Forgets which modifier keys are held. Call it when key events may have
  // been missed, e.g. on focus changes.
  void Clear() { sides_ = 0; }

 private:
  // apl::Modifier side bits of the keys held, and kCapsLock.
  uint32_t sides_ = 0;
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_APL_KEY_TRACKER_H_
