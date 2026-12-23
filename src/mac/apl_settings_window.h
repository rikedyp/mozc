// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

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

// Reads the file at |path|, and if something is wrong with it, opens the
// settings window (or keeps the open one, with its unsaved changes) and shows
// what. Does nothing if the file is fine by now, e.g. because an editor was
// still writing it.
+ (void)reportErrorWithSettingsPath:(const std::filesystem::path &)path;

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
