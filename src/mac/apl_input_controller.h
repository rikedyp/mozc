// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The InputMethodKit controller of the APL input method. IMK makes one per
// client application. Each key event goes to the app's one AplKeyHandler,
// which runs the APL core in process; the controller inserts the glyph, if
// any, itself. There is no server, no IPC and no renderer.

#import <InputMethodKit/InputMethodKit.h>

#include <filesystem>

@interface AplInputController : IMKInputController

// Makes the input method use the settings file at |path| from now on,
// instead of apl::DefaultSettingsPath(). For tests.
+ (void)useSettingsPathForTesting:(const std::filesystem::path &)path;

@end
