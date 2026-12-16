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
  // a modifier the state reports without a tracked key, and kShift.
  // Returns false for releases and for the modifier keys themselves.
  bool Translate(uint keyval, uint keycode, uint state, apl::KeyInput* input);

  // Forgets which modifier keys are held. Call it when key events may have
  // been missed, e.g. on focus changes.
  void Clear() { sides_ = 0; }

 private:
  uint32_t sides_ = 0;  // apl::Modifier side bits of the keys held.
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_APL_KEY_TRACKER_H_
