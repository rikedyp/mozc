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

// The APL IME settings window, inside the input method app. The input menu's
// Preferences item opens it. It reads and writes the settings only through
// the APL core's loader and saver (apl/settings.h); the input method picks
// up a change when it is next activated.

#import <Cocoa/Cocoa.h>

#include <filesystem>

#include "apl/settings.h"

@interface AplSettingsWindowController : NSWindowController <NSWindowDelegate>

// Opens the settings window for the file at |path|, reading the file again
// unless the window is already open, and brings it to the front.
+ (void)showWithSettingsPath:(const std::filesystem::path &)path;

// Loads the settings from |path| into a new window, which is not shown.
- (instancetype)initWithSettingsPath:(const std::filesystem::path &)path;

// The controls. Public for tests.
@property(readonly) NSPopUpButton *layoutPopUp;
@property(readonly) NSArray<NSButton *> *shiftKeyButtons;  // As kShiftKeys.
@property(readonly) NSTextField *prefixField;
@property(readonly) NSTextField *warningLabel;

- (void)showSettings:(const mozc::apl::Settings &)settings;
- (mozc::apl::Settings)settingsFromControls;
// Saves the controls to the file. On failure, shows why if the window is
// visible, and returns NO.
- (BOOL)save;

@end
