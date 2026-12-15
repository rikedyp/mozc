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

// Turns APL shifting input on for users who have never configured it.
//
// The proto default for Config.apl_config.layout is empty (off), so upstream
// Mozc behaviour and its tests are unchanged. The APL IME server calls
// MaybeEnableDefaultLayout() once at startup instead: if the stored config has
// no apl_config yet, it gets the default layout. A user who sets the layout to
// "" afterwards keeps it off, because apl_config is then present.

#ifndef MOZC_APL_DEFAULT_CONFIG_H_
#define MOZC_APL_DEFAULT_CONFIG_H_

#include "absl/strings/string_view.h"
#include "protocol/config.pb.h"

namespace mozc {
namespace apl {

// The layout used until the locale is chosen from the registered input
// profile or the OS layout (PLAN.md §7.1).
inline constexpr absl::string_view kDefaultLayout = "en-GB";

// Sets apl_config.layout to kDefaultLayout if |config| has no apl_config.
// Returns true if |config| was changed.
bool ApplyDefaultAplConfig(config::Config* config);

// Applies ApplyDefaultAplConfig() to the stored config, and saves it if it
// changed.
void MaybeEnableDefaultLayout();

}  // namespace apl
}  // namespace mozc

#endif  // MOZC_APL_DEFAULT_CONFIG_H_
