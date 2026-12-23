// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#import "mac/apl_input_controller.h"

#import <Carbon/Carbon.h>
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

// Whether |event| came from an ISO keyboard. The keyboards on one Mac can
// differ, so this asks about the event's own; if the event does not say, about
// the last one used.
bool IsFromIsoKeyboard(NSEvent *event) {
  const CGEventRef cgEvent = [event CGEvent];
  int64_t type = cgEvent != nullptr
                     ? CGEventGetIntegerValueField(cgEvent, kCGKeyboardEventKeyboardType)
                     : 0;
  if (type <= 0) {
    type = LMGetKbdType();
  }
  return KBGetLayoutType(static_cast<SInt16>(type)) == kKeyboardISO;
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
  [super activateServer:sender];
  // Picks up a change made in the settings window or by another process.
  Handler().Activate();
  if (!Handler().TakeSettingsError().empty()) {
    // Not from inside InputMethodKit's call: the window takes the focus.
    const std::filesystem::path path = Handler().settings_path();
    dispatch_async(dispatch_get_main_queue(), ^{
      [AplSettingsWindowController reportErrorWithSettingsPath:path];
    });
  }
}

- (void)deactivateServer:(id)sender {
  Handler().Deactivate();
  [super deactivateServer:sender];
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
      Handler().OnKeyDown(keyCode, flags, characters != nullptr ? characters : "",
                          IsFromIsoKeyboard(event));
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
  // The window shows what is wrong with the settings file, if anything. Take
  // the error, so that it is not reported again when the window gets the focus.
  Handler().ReloadSettings();
  Handler().TakeSettingsError();
  [AplSettingsWindowController showWithSettingsPath:Handler().settings_path()];
}

@end
