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

// The IBus engines the APL IME offers, and the XML that lists them.

#ifndef MOZC_UNIX_IBUS_IBUS_CONFIG_H_
#define MOZC_UNIX_IBUS_IBUS_CONFIG_H_

#include <string>
#include <vector>

namespace mozc {
namespace ibus {

// One IBus engine: an input source in the desktop's settings.
struct Engine {
  std::string name;
  std::string longname;
  // The XKB layout the desktop switches to with the engine, or "default" for
  // whichever is active.
  std::string layout;
  std::string layout_variant;
  std::string layout_option;
  // Greater numbers come first in IBus's lists.
  int rank = 0;
  std::string symbol;
  // The language the desktop lists the engine under, e.g. "fr".
  std::string language;
};

// The engine that follows the current layout ("apl-ime"), and any added.
class IbusConfig {
 public:
  IbusConfig();
  IbusConfig(const IbusConfig&) = delete;
  IbusConfig& operator=(const IbusConfig&) = delete;

  // Adds generated engines (one per keyboard layout, see xkb_layouts.h) after
  // those already there. An engine whose name is already taken is skipped.
  void AddEngines(const std::vector<Engine>& engines);

  const std::vector<Engine>& engines() const { return engines_; }

  // The <engines> element that ibus-daemon reads from the engine's --xml.
  std::string GetEnginesXml() const;

 private:
  std::vector<Engine> engines_;
};

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_IBUS_CONFIG_H_
