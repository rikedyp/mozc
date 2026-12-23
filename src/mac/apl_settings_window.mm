// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#import "mac/apl_settings_window.h"

#import <Cocoa/Cocoa.h>

#include <cstddef>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>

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
    {@"Left Option", &Settings::shift_left_alt},
};

NSString *ToNSString(std::string_view text) {
  return [[NSString alloc] initWithBytes:text.data()
                                  length:text.size()
                                encoding:NSUTF8StringEncoding] ?: @"";
}

NSTextField *Label(NSString *text) { return [NSTextField labelWithString:text]; }

}  // namespace

static AplSettingsWindowController *gShared = nil;

@implementation AplSettingsWindowController {
  std::filesystem::path _path;
  Settings _loaded;  // What the file held.
  NSString *_loadError;  // What could not be read, or nil. Not shown yet.
}

+ (void)showWithSettingsPath:(const std::filesystem::path &)path {
  if (gShared == nil || ![[gShared window] isVisible]) {
    gShared = [[AplSettingsWindowController alloc] initWithSettingsPath:path];
    [[gShared window] center];
  }
  [gShared bringForward];
}

+ (void)reportErrorWithSettingsPath:(const std::filesystem::path &)path {
  const std::string error = mozc::apl::LoadSettings(path).error;
  if (error.empty()) {
    return;
  }
  if (gShared != nil && [[gShared window] isVisible]) {
    gShared->_loadError = ToNSString(error);
  }
  [self showWithSettingsPath:path];
}

- (void)bringForward {
  // The input method app has no Dock icon, so it must bring itself forward.
  [NSApp activateIgnoringOtherApps:YES];
  [self showWindow:nil];
  [self.window makeKeyAndOrderFront:nil];
  if (_loadError != nil) {
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = @"Some APL IME settings could not be read, so their defaults are used.";
    alert.informativeText =
        [NSString stringWithFormat:@"Saving replaces them.\n\n%@", _loadError];
    [alert beginSheetModalForWindow:self.window completionHandler:nil];
    _loadError = nil;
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
      Label(ToNSString(std::string(mozc::apl::kLayoutLabel) + ":"));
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

  const mozc::apl::LoadedSettings loaded = mozc::apl::LoadSettings(_path);
  if (!loaded.error.empty()) {
    _loadError = ToNSString(loaded.error);
  }
  _loaded = loaded.settings;
  [self showSettings:_loaded];
  return self;
}

- (void)showSettings:(const Settings &)settings {
  [_layoutPopUp removeAllItems];
  for (const std::string_view locale : mozc::apl::Layout::Locales()) {
    [_layoutPopUp addItemWithTitle:ToNSString(mozc::apl::Layout::DisplayName(locale))];
    _layoutPopUp.lastItem.representedObject = ToNSString(locale);
  }
  // A layout the file names but the core does not have, e.g. "" (off).
  if (mozc::apl::Layout::Get(settings.layout) == nullptr) {
    [_layoutPopUp addItemWithTitle:settings.layout.empty()
                                       ? @"Off"
                                       : ToNSString(settings.layout + " (unknown)")];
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
  // The keys in kShiftKeys, which leaves out Windows-only ones.
  const bool any = settings.shift_right_alt || settings.shift_left_alt ||
                   settings.shift_left_ctrl || settings.shift_right_ctrl ||
                   settings.shift_meta;
  _warningLabel.stringValue =
      any ? @"" : @"No APL shift key is chosen: glyphs cannot be typed by chord.";
}

- (BOOL)save {
  const Settings settings = [self settingsFromControls];
  if (const auto saved = mozc::apl::SaveSettings(_path, settings); !saved.has_value()) {
    if ([self.window isVisible]) {
      NSAlert *alert = [[NSAlert alloc] init];
      alert.messageText = @"The settings were not saved.";
      alert.informativeText = ToNSString(saved.error());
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
