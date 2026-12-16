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

#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>

#include <cstdint>
#include <filesystem>

#include "apl/core.h"
#include "apl/settings_path.h"
#include "mac/apl_key_handler.h"
#import "mac/apl_settings_window.h"

namespace {

// There is one keyboard and one settings file, so all controllers share the
// handler. IMK calls the controllers on the main thread only.
mozc::mac::AplKeyHandler *gHandler = nullptr;

mozc::mac::AplKeyHandler &Handler() {
  if (gHandler == nullptr) {
    gHandler = new mozc::mac::AplKeyHandler(mozc::apl::DefaultSettingsPath());
  }
  return *gHandler;
}

}  // namespace

@implementation AplInputController

+ (void)useSettingsPathForTesting:(const std::filesystem::path &)path {
  delete gHandler;
  gHandler = new mozc::mac::AplKeyHandler(path);
}

- (NSUInteger)recognizedEvents:(id)sender {
  // Flags-changed events tell the right modifier keys from the left ones
  // when a key-down event does not say.
  return NSEventMaskKeyDown | NSEventMaskFlagsChanged;
}

- (void)activateServer:(id)sender {
  // A controller made without a server (the unit tests) skips
  // InputMethodKit's own handling, which raises on newer macOS releases.
  if ([self server] != nil) {
    [super activateServer:sender];
  }
  // Picks up a change made in the settings window or by another process.
  Handler().Activate();
}

- (void)deactivateServer:(id)sender {
  Handler().Deactivate();
  if ([self server] != nil) {
    [super deactivateServer:sender];
  }
}

- (BOOL)handleEvent:(NSEvent *)event client:(id)sender {
  // Whatever is not claimed goes to the application as if this input method
  // were not there: the answer is NO.
  if (event == nil) {
    return NO;
  }
  const uint16_t keyCode = [event keyCode];
  const uint32_t flags = static_cast<uint32_t>([event modifierFlags]);
  if ([event type] == NSEventTypeFlagsChanged) {
    Handler().OnFlagsChanged(keyCode, flags);
    return NO;
  }
  if ([event type] != NSEventTypeKeyDown) {
    return NO;
  }
  const char *characters = [[event characters] UTF8String];
  const mozc::apl::Action action =
      Handler().OnKeyDown(keyCode, flags, characters != nullptr ? characters : "");
  if (action.kind != mozc::apl::Action::Kind::kCommit || sender == nil) {
    return NO;
  }
  NSString *text = [[NSString alloc] initWithBytes:action.text.data()
                                            length:action.text.size()
                                          encoding:NSUTF8StringEncoding];
  if (text == nil) {
    return NO;
  }
  [sender insertText:text replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
  return YES;
}

- (NSMenu *)menu {
  // IMK shows these items in the input menu while this input method is
  // selected, and sends their actions to the controller.
  NSMenu *menu = [[NSMenu alloc] initWithTitle:@"APL IME"];
  [menu addItemWithTitle:@"Preferences…" action:@selector(showPreferences:) keyEquivalent:@""];
  return menu;
}

- (void)showPreferences:(id)sender {
  [AplSettingsWindowController showWithSettingsPath:Handler().settings_path()];
}

@end
