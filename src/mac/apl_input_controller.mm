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


#import "mac/apl_input_controller.h"

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>
#import <os/log.h>

#include <cstdint>
#include <optional>
#include <string>

#include "absl/strings/string_view.h"
#include "mac/apl_key_translator.h"

namespace {

using mozc::mac::AplSettings;
using mozc::mac::ModifierSideTracker;

constexpr uint32_t kChordFlags =
    mozc::mac::kMacFlagControl | mozc::mac::kMacFlagOption | mozc::mac::kMacFlagCommand;

// There is one keyboard, so the settings and the modifier state are shared by
// all controllers (IMK makes one per client). Only used on the main thread.
AplSettings *gSettings = new AplSettings;
ModifierSideTracker *gSideTracker = new ModifierSideTracker;
bool gDebug = true;

os_log_t Log() {
  static os_log_t log = os_log_create(
      [[[NSBundle mainBundle] bundleIdentifier] UTF8String] ?: "AplIme", "keys");
  return log;
}

bool BoolDefault(NSUserDefaults *defaults, NSString *key, bool default_value) {
  id value = [defaults objectForKey:key];
  if (value == nil || ![value respondsToSelector:@selector(boolValue)]) {
    return default_value;
  }
  return [value boolValue];
}

// Reads the settings from the user defaults of the bundle identifier, e.g.
//   defaults write com.dyalog.inputmethod.AplImeTest layout en-US
//   defaults write com.dyalog.inputmethod.AplImeTest shiftRightOption -bool NO
// A key that is not set has the default of AplSettings.
void LoadSettings() {
  NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
  AplSettings settings;
  NSString *layout = [defaults stringForKey:@"layout"];
  if (layout != nil) {
    settings.layout = [layout UTF8String];
  }
  settings.shift_right_option =
      BoolDefault(defaults, @"shiftRightOption", settings.shift_right_option);
  settings.shift_right_control =
      BoolDefault(defaults, @"shiftRightControl", settings.shift_right_control);
  settings.shift_left_control =
      BoolDefault(defaults, @"shiftLeftControl", settings.shift_left_control);
  settings.shift_right_command =
      BoolDefault(defaults, @"shiftRightCommand", settings.shift_right_command);
  // On unless turned off: this is a test build, and only chords are logged.
  gDebug = BoolDefault(defaults, @"debug", true);
  *gSettings = settings;
  os_log(Log(),
         "settings: layout=%{public}s rightOption=%d rightControl=%d leftControl=%d "
         "rightCommand=%d debug=%d",
         settings.layout.c_str(), settings.shift_right_option, settings.shift_right_control,
         settings.shift_left_control, settings.shift_right_command, gDebug);
}

}  // namespace

@implementation AplInputController

- (NSUInteger)recognizedEvents:(id)sender {
  // Flags-changed events are needed to tell the right modifier keys from the
  // left ones when a key-down event does not say.
  return NSEventMaskKeyDown | NSEventMaskFlagsChanged;
}

- (void)activateServer:(id)sender {
  [super activateServer:sender];
  // The modifier keys may have changed while another client or input source
  // had the keyboard.
  gSideTracker->Clear();
  LoadSettings();
}

- (void)deactivateServer:(id)sender {
  gSideTracker->Clear();
  [super deactivateServer:sender];
}

- (BOOL)handleEvent:(NSEvent *)event client:(id)sender {
  // Whatever goes wrong, the answer is NO: the key then goes to the
  // application as if this input method were not there.
  if (event == nil || [event isEqual:[NSNull null]]) {
    return NO;
  }
  const NSEventType type = [event type];
  if (type != NSEventTypeKeyDown && type != NSEventTypeFlagsChanged) {
    return NO;
  }
  const uint16_t keyCode = [event keyCode];
  const uint32_t rawFlags = static_cast<uint32_t>([event modifierFlags]);

  if (type == NSEventTypeFlagsChanged) {
    gSideTracker->OnFlagsChanged(keyCode, rawFlags);
    if (gDebug) {
      os_log(Log(), "flagsChanged keyCode=0x%{public}02x flags=0x%{public}08x sides=0x%{public}08x",
             keyCode, rawFlags, gSideTracker->WithSides(rawFlags));
    }
    return NO;
  }

  if ((rawFlags & kChordFlags) == 0) {
    // An ordinary key. Never logged.
    return NO;
  }
  const uint32_t flags = gSideTracker->WithSides(rawFlags);
  const std::optional<absl::string_view> glyph =
      mozc::mac::AplGlyphForKey(keyCode, flags, *gSettings);
  if (gDebug) {
    // Chords only: the key code and modifiers of ordinary typing never get
    // here.
    os_log(Log(),
           "keyDown keyCode=0x%{public}02x rawFlags=0x%{public}08x flags=0x%{public}08x "
           "secureInput=%d -> %{public}s",
           keyCode, rawFlags, flags, IsSecureEventInputEnabled() ? 1 : 0,
           glyph.has_value() ? std::string(*glyph).c_str() : "(not handled)");
  }
  if (!glyph.has_value()) {
    return NO;
  }
  NSString *text = [[NSString alloc] initWithBytes:glyph->data()
                                            length:glyph->size()
                                          encoding:NSUTF8StringEncoding];
  if (text == nil || sender == nil) {
    return NO;
  }
  [sender insertText:text replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
  return YES;
}

- (NSMenu *)menu {
  return nil;
}

@end
