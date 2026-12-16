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

#import "mac/apl_settings_window.h"

#import <Cocoa/Cocoa.h>

#include <cstddef>
#include <filesystem>
#include <iterator>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "apl/layout.h"
#include "apl/settings.h"

namespace {

using ::mozc::apl::Settings;

struct ShiftKey {
  NSString *title;
  bool Settings::*field;
};
const ShiftKey kShiftKeys[] = {
    {@"Right Control", &Settings::shift_right_ctrl},
    {@"Right Option", &Settings::shift_right_alt},
    {@"Left Control", &Settings::shift_left_ctrl},
    {@"Command (either side)", &Settings::shift_meta},
};

NSString *ToNSString(absl::string_view text) {
  return [[NSString alloc] initWithBytes:text.data()
                                  length:text.size()
                                encoding:NSUTF8StringEncoding] ?: @"";
}

NSTextField *Label(NSString *text) { return [NSTextField labelWithString:text]; }

}  // namespace

@implementation AplSettingsWindowController {
  std::filesystem::path _path;
  Settings _loaded;  // What the file held.
  NSString *_loadError;  // Why the file could not be read, or nil.
}

+ (void)showWithSettingsPath:(const std::filesystem::path &)path {
  static AplSettingsWindowController *shared = nil;
  if (shared == nil || ![[shared window] isVisible]) {
    shared = [[AplSettingsWindowController alloc] initWithSettingsPath:path];
    [[shared window] center];
  }
  // The input method app has no Dock icon, so it must bring itself forward.
  [NSApp activateIgnoringOtherApps:YES];
  [shared showWindow:nil];
  [[shared window] makeKeyAndOrderFront:nil];
  if (shared->_loadError != nil) {
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = @"The settings could not be read, so the defaults are shown.";
    alert.informativeText = [NSString stringWithFormat:@"Saving replaces the file.\n\n%@",
                                                       shared->_loadError];
    [alert beginSheetModalForWindow:[shared window] completionHandler:nil];
    shared->_loadError = nil;
  }
}

- (instancetype)initWithSettingsPath:(const std::filesystem::path &)path {
  NSWindow *window =
      [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 360, 240)
                                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                    backing:NSBackingStoreBuffered
                                      defer:YES];
  if ((self = [super initWithWindow:window]) == nil) {
    return nil;
  }
  _path = path;
  window.title = @"APL IME Preferences";
  window.releasedWhenClosed = NO;
  window.delegate = self;

  _layoutPopUp = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
  NSMutableArray<NSButton *> *shiftKeyButtons = [NSMutableArray array];
  for (const ShiftKey &key : kShiftKeys) {
    [shiftKeyButtons addObject:[NSButton checkboxWithTitle:key.title
                                                    target:self
                                                    action:@selector(updateWarning:)]];
  }
  _shiftKeyButtons = shiftKeyButtons;
  _prefixField = [NSTextField textFieldWithString:@""];
  [_prefixField.widthAnchor constraintEqualToConstant:40].active = YES;
  _warningLabel = [NSTextField wrappingLabelWithString:@""];
  _warningLabel.textColor = [NSColor systemRedColor];

  NSMutableArray *rows = [NSMutableArray array];
  NSTextField *layoutLabel =
      Label(ToNSString(absl::StrCat(mozc::apl::kLayoutLabel, ":")));
  layoutLabel.toolTip = ToNSString(mozc::apl::kLayoutHelp);
  _layoutPopUp.toolTip = layoutLabel.toolTip;
  [rows addObject:@[ layoutLabel, _layoutPopUp ]];
  for (size_t i = 0; i < std::size(kShiftKeys); ++i) {
    [rows addObject:@[ i == 0 ? Label(@"APL shift keys:") : Label(@""),
                       _shiftKeyButtons[i] ]];
  }
  [rows addObject:@[ Label(@"Prefix key:"), _prefixField ]];
  NSGridView *grid = [NSGridView gridViewWithViews:rows];
  [grid columnAtIndex:0].xPlacement = NSGridCellPlacementTrailing;
  grid.rowAlignment = NSGridRowAlignmentFirstBaseline;

  NSButton *cancel = [NSButton buttonWithTitle:@"Cancel" target:self action:@selector(cancel:)];
  cancel.keyEquivalent = @"\e";
  NSButton *ok = [NSButton buttonWithTitle:@"Save" target:self action:@selector(saveAndClose:)];
  ok.keyEquivalent = @"\r";
  NSStackView *buttons = [NSStackView stackViewWithViews:@[ cancel, ok ]];

  NSStackView *content = [NSStackView stackViewWithViews:@[ grid, _warningLabel, buttons ]];
  content.orientation = NSUserInterfaceLayoutOrientationVertical;
  content.alignment = NSLayoutAttributeTrailing;
  content.edgeInsets = NSEdgeInsetsMake(20, 20, 20, 20);
  [_warningLabel.widthAnchor constraintEqualToAnchor:grid.widthAnchor].active = YES;
  window.contentView = content;
  // As small as the controls allow, so that no row takes up spare height.
  [window setContentSize:content.fittingSize];

  absl::StatusOr<Settings> loaded = mozc::apl::LoadSettings(_path);
  if (!loaded.ok()) {
    _loadError = ToNSString(loaded.status().message());
  }
  _loaded = loaded.ok() ? *loaded : Settings();
  [self showSettings:_loaded];
  return self;
}

- (void)showSettings:(const Settings &)settings {
  [_layoutPopUp removeAllItems];
  for (const absl::string_view locale : mozc::apl::Layout::Locales()) {
    [_layoutPopUp addItemWithTitle:ToNSString(mozc::apl::Layout::DisplayName(locale))];
    _layoutPopUp.lastItem.representedObject = ToNSString(locale);
  }
  // A layout the file names but the core does not have, e.g. "" (off).
  if (mozc::apl::Layout::Get(settings.layout) == nullptr) {
    [_layoutPopUp addItemWithTitle:settings.layout.empty()
                                       ? @"Off"
                                       : ToNSString(absl::StrCat(settings.layout, " (unknown)"))];
    _layoutPopUp.lastItem.representedObject = ToNSString(settings.layout);
  }
  [_layoutPopUp selectItemAtIndex:[_layoutPopUp indexOfItemWithRepresentedObject:ToNSString(
                                                    settings.layout)]];
  for (size_t i = 0; i < std::size(kShiftKeys); ++i) {
    _shiftKeyButtons[i].state =
        settings.*kShiftKeys[i].field ? NSControlStateValueOn : NSControlStateValueOff;
  }
  _prefixField.stringValue = ToNSString(settings.prefix_key);
  [self updateWarning:nil];
}

- (Settings)settingsFromControls {
  Settings settings = _loaded;
  NSString *layout = _layoutPopUp.selectedItem.representedObject;
  settings.layout = layout != nil ? layout.UTF8String : "";
  for (size_t i = 0; i < std::size(kShiftKeys); ++i) {
    settings.*kShiftKeys[i].field = _shiftKeyButtons[i].state == NSControlStateValueOn;
  }
  // One character at most, as typed (which may be several code points).
  NSString *prefix = _prefixField.stringValue;
  if (prefix.length > 0) {
    prefix = [prefix substringWithRange:[prefix rangeOfComposedCharacterSequenceAtIndex:0]];
  }
  settings.prefix_key = prefix.UTF8String;
  return settings;
}

- (void)updateWarning:(id)sender {
  const Settings settings = [self settingsFromControls];
  const bool any = settings.shift_right_alt || settings.shift_left_ctrl ||
                   settings.shift_right_ctrl || settings.shift_meta;
  _warningLabel.stringValue =
      any ? @"" : @"No APL shift key is chosen: glyphs cannot be typed by chord.";
}

- (BOOL)save {
  const Settings settings = [self settingsFromControls];
  if (absl::Status status = mozc::apl::SaveSettings(_path, settings); !status.ok()) {
    if ([self.window isVisible]) {
      NSAlert *alert = [[NSAlert alloc] init];
      alert.messageText = @"The settings were not saved.";
      alert.informativeText = ToNSString(status.message());
      [alert beginSheetModalForWindow:self.window completionHandler:nil];
    }
    return NO;
  }
  _loaded = settings;
  return YES;
}

- (void)saveAndClose:(id)sender {
  if ([self save]) {
    [self.window close];
  }
}

- (void)cancel:(id)sender {
  [self.window close];
}

- (void)windowWillClose:(NSNotification *)notification {
  // Hand the keyboard back to the application that was in front; activating
  // it activates the input method there, which reloads the settings.
  [NSApp hide:nil];
}

@end
