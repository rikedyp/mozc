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

// The server session's adapter to the core's shifting rule (apl/core.h), for
// key events that arrive as commands::KeyEvent. It goes with the server.
//
// Resolves a key event to an APL glyph for shifting input: the APL shift key
// (AltGr, Left Ctrl, Right Ctrl or Meta, as configured) held with a key, alone
// or with Shift.
//
// The physical key comes from commands::KeyEvent::physical_key, so the result
// does not depend on the OS keyboard layout. The level comes from the
// modifier bits. Clients must report which side's Ctrl and Alt are held
// (LEFT_CTRL, RIGHT_ALT, ...), and must keep SHIFT on events where Ctrl or
// Alt is held.

#ifndef MOZC_APL_SHIFT_RESOLVER_H_
#define MOZC_APL_SHIFT_RESOLVER_H_

#include <optional>

#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace apl {

// Returns true if |key| has a configured APL shift key held, and no other Ctrl
// or Alt key that would make it an application shortcut instead (the rule is
// apl::IsAplShiftHeld in apl/core.h; unset AplConfig fields take their proto
// defaults):
// - AltGr: RIGHT_ALT without LEFT_ALT. Any Ctrl bit is ignored, because
//   Windows reports a fake left Ctrl with AltGr, and Windows treats Ctrl+RAlt
//   as AltGr anyway.
// - Left Ctrl / Right Ctrl: that side's Ctrl bit, with no Alt bit at all.
// - Meta (the Windows / Command / Super key, either side): any Meta bit, with
//   no Alt and no Ctrl bit.
// A generic CTRL or ALT bit without side information never counts.
bool IsAplShiftHeld(const commands::KeyEvent& key,
                    const config::Config::AplConfig& config);

// Returns the glyph for |key| in |layout|, or std::nullopt if |key| has no
// physical_key, is a special key, has no APL shift key held, or the layout
// has no glyph for that key and level. Shift selects the second level; Caps
// Lock is ignored.
std::optional<absl::string_view> ResolveShiftedGlyph(
    const commands::KeyEvent& key, const config::Config::AplConfig& config,
    const Layout& layout);

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_SHIFT_RESOLVER_H_
