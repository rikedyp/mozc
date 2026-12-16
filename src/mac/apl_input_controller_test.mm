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

// The InputMethodKit controller and the settings window, driven as IMK and a
// person would, without a running input method server.

#import "mac/apl_input_controller.h"

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>

#include <filesystem>
#include <string>

#include "absl/status/statusor.h"
#include "apl/settings.h"
#import "mac/apl_settings_window.h"
#include "testing/gunit.h"

// A client application that records what the input method inserts.
@interface AplMockClient : NSObject
@property(readonly) NSMutableString *text;
@end

@implementation AplMockClient
- (instancetype)init {
  if ((self = [super init])) {
    _text = [NSMutableString string];
  }
  return self;
}
- (NSString *)bundleIdentifier {
  return @"com.example.client";
}
// IMKInputController's initializer accepts a client only if it looks like the
// proxy InputMethodKit passes (macOS 15 checks; macOS 13 did not).
- (NSConnection *)connectionForProxy {
  return nil;
}
- (void)insertText:(NSString *)string replacementRange:(NSRange)range {
  [_text appendString:string];
}
@end

namespace {

namespace fs = std::filesystem;

std::string Str(NSString *string) { return string != nil ? string.UTF8String : "(nil)"; }

// NSEvent.modifierFlags of a key pressed with Right Control: the
// device-independent bit and NX_DEVICERCTLKEYMASK.
constexpr NSEventModifierFlags kRightControl = NSEventModifierFlagControl | 0x2000;
constexpr NSEventModifierFlags kRightOption = NSEventModifierFlagOption | 0x40;
constexpr NSEventModifierFlags kLeftShift = NSEventModifierFlagShift | 0x2;

NSEvent *KeyDown(unsigned short keyCode, NSEventModifierFlags flags, NSString *characters) {
  return [NSEvent keyEventWithType:NSEventTypeKeyDown
                          location:NSZeroPoint
                     modifierFlags:flags
                         timestamp:0
                      windowNumber:0
                           context:nil
                        characters:characters
       charactersIgnoringModifiers:characters
                         isARepeat:NO
                           keyCode:keyCode];
}

NSEvent *FlagsChanged(unsigned short keyCode, NSEventModifierFlags flags) {
  return [NSEvent keyEventWithType:NSEventTypeFlagsChanged
                          location:NSZeroPoint
                     modifierFlags:flags
                         timestamp:0
                      windowNumber:0
                           context:nil
                        characters:@""
       charactersIgnoringModifiers:@""
                         isARepeat:NO
                           keyCode:keyCode];
}

class AplInputControllerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(::testing::TempDir()) /
           ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir_);
    path_ = dir_ / "config1.db";
    [AplInputController useSettingsPathForTesting:path_];
    client_ = [[AplMockClient alloc] init];
    controller_ = [[AplInputController alloc] initWithServer:nil delegate:nil client:client_];
    [controller_ activateServer:client_];
  }
  void TearDown() override { fs::remove_all(dir_); }

  BOOL Handle(NSEvent *event) { return [controller_ handleEvent:event client:client_]; }

  fs::path dir_;
  fs::path path_;
  AplMockClient *client_;
  AplInputController *controller_;
};

TEST_F(AplInputControllerTest, RecognizesKeyDownAndFlagsChanged) {
  EXPECT_EQ([controller_ recognizedEvents:client_],
            NSEventMaskKeyDown | NSEventMaskFlagsChanged);
}

TEST_F(AplInputControllerTest, InsertsGlyphsForChords) {
  EXPECT_FALSE(Handle(FlagsChanged(kVK_RightControl, kRightControl)));
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_R, kRightControl, @"\x12")));
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_E, kRightControl | kLeftShift, @"\x05")));
  EXPECT_EQ(Str(client_.text), "⍴⍷");
}

TEST_F(AplInputControllerTest, LeavesPlainTypingToTheApplication) {
  EXPECT_FALSE(Handle(KeyDown(kVK_ANSI_R, 0, @"r")));
  EXPECT_FALSE(Handle(KeyDown(kVK_ANSI_2, kLeftShift, @"\"")));
  EXPECT_FALSE(Handle(KeyDown(kVK_ANSI_R, NSEventModifierFlagCommand | 0x8, @"r")));
  EXPECT_FALSE(Handle(KeyDown(kVK_ANSI_R, kRightOption, @"®")));
  EXPECT_EQ(Str(client_.text), "");
}

TEST_F(AplInputControllerTest, SideFromFlagsChanged) {
  // Neither event says which Control key is held.
  EXPECT_FALSE(Handle(KeyDown(kVK_ANSI_R, NSEventModifierFlagControl, @"\x12")));
  EXPECT_FALSE(Handle(FlagsChanged(kVK_RightControl, NSEventModifierFlagControl)));
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_R, NSEventModifierFlagControl, @"\x12")));
  EXPECT_EQ(Str(client_.text), "⍴");
}

TEST_F(AplInputControllerTest, ReloadsTheSettingsOnActivation) {
  mozc::apl::Settings settings;
  settings.shift_right_alt = true;
  settings.shift_right_ctrl = false;
  ASSERT_TRUE(mozc::apl::SaveSettings(path_, settings).ok());
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_R, kRightControl, @"\x12")));
  [controller_ deactivateServer:client_];
  [controller_ activateServer:client_];
  EXPECT_FALSE(Handle(KeyDown(kVK_ANSI_R, kRightControl, @"\x12")));
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_R, kRightOption, @"®")));
  EXPECT_EQ(Str(client_.text), "⍴⍴");
}

TEST_F(AplInputControllerTest, MenuHasPreferences) {
  NSMenu *menu = [controller_ menu];
  ASSERT_EQ(menu.numberOfItems, 1);
  EXPECT_EQ([menu itemAtIndex:0].action, @selector(showPreferences:));
}

TEST_F(AplInputControllerTest, SettingsWindowShowsAndSaves) {
  mozc::apl::Settings settings;
  settings.layout = "en-US";
  settings.prefix_key = "`";
  ASSERT_TRUE(mozc::apl::SaveSettings(path_, settings).ok());

  AplSettingsWindowController *window =
      [[AplSettingsWindowController alloc] initWithSettingsPath:path_];
  EXPECT_EQ([window settingsFromControls], settings);
  EXPECT_EQ(Str(window.layoutPopUp.titleOfSelectedItem), "US");
  EXPECT_EQ(Str(window.shiftKeyButtons[0].title), "Right Control");
  EXPECT_EQ(window.shiftKeyButtons[0].state, NSControlStateValueOn);
  EXPECT_EQ(Str(window.warningLabel.stringValue), "");

  // Turn Right Option on and switch the layout, as a person would.
  [window.shiftKeyButtons[1] performClick:nil];
  [window.layoutPopUp selectItemWithTitle:@"UK"];
  window.prefixField.stringValue = @"§x";
  ASSERT_TRUE([window save]);
  absl::StatusOr<mozc::apl::Settings> saved = mozc::apl::LoadSettings(path_);
  ASSERT_TRUE(saved.ok());
  settings.layout = "en-GB";
  settings.shift_right_alt = true;
  settings.prefix_key = "§";
  EXPECT_EQ(*saved, settings);

  // The input method picks the change up on its next activation.
  [controller_ activateServer:client_];
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_R, kRightOption, @"®")));
  EXPECT_EQ(Str(client_.text), "⍴");
}

TEST_F(AplInputControllerTest, SettingsWindowWarnsWithoutShiftKeys) {
  AplSettingsWindowController *window =
      [[AplSettingsWindowController alloc] initWithSettingsPath:path_];
  [window.shiftKeyButtons[0] performClick:nil];  // Right Control off.
  EXPECT_NE(Str(window.warningLabel.stringValue), "");
}

TEST_F(AplInputControllerTest, SettingsWindowShowsAnUnknownLayout) {
  mozc::apl::Settings settings;
  settings.layout = "";
  ASSERT_TRUE(mozc::apl::SaveSettings(path_, settings).ok());
  AplSettingsWindowController *window =
      [[AplSettingsWindowController alloc] initWithSettingsPath:path_];
  EXPECT_EQ(Str(window.layoutPopUp.titleOfSelectedItem), "Off");
  EXPECT_EQ([window settingsFromControls].layout, "");
}

}  // namespace
