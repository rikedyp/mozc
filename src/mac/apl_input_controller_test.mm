// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The InputMethodKit controller and the settings window, driven as IMK and a
// person would, without a running input method server.

#import "mac/apl_input_controller.h"

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>

#include <filesystem>
#include <fstream>
#include <string>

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

// A key-down from a keyboard of |keyboardType|: a gestalt keyboard type.
NSEvent *KeyDownFromKeyboard(int64_t keyboardType, CGKeyCode keyCode) {
  CGEventRef cgEvent = CGEventCreateKeyboardEvent(nullptr, keyCode, true);
  CGEventSetIntegerValueField(cgEvent, kCGKeyboardEventKeyboardType, keyboardType);
  CGEventSetFlags(cgEvent, static_cast<CGEventFlags>(kRightControl));
  NSEvent *event = [NSEvent eventWithCGEvent:cgEvent];
  CFRelease(cgEvent);
  return event;
}

class AplInputControllerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    dir_ = fs::path(::testing::TempDir()) /
           ::testing::UnitTest::GetInstance()->current_test_info()->name();
    fs::remove_all(dir_);
    path_ = dir_ / "settings.json";
    [AplInputController useSettingsPathForTesting:path_];
    client_ = [[AplMockClient alloc] init];
    // No client at creation: macOS 15's IMKInputController rejects any but the
    // proxy InputMethodKit passes, and the controller uses only the client
    // each call is given.
    controller_ = [[AplInputController alloc] initWithServer:nil delegate:nil client:nil];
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

TEST_F(AplInputControllerTest, KeysLeftOf1AndZOnEachKeyboardType) {
  constexpr int64_t kAnsi = 40;  // gestaltThirdPartyANSIKbd
  constexpr int64_t kIso = 41;   // gestaltThirdPartyISOKbd
  EXPECT_TRUE(Handle(KeyDownFromKeyboard(kAnsi, kVK_ANSI_Grave)));
  EXPECT_EQ(Str(client_.text), "⋄");
  EXPECT_TRUE(Handle(KeyDownFromKeyboard(kIso, kVK_ISO_Section)));
  EXPECT_EQ(Str(client_.text), "⋄⋄");
  EXPECT_TRUE(Handle(KeyDownFromKeyboard(kIso, kVK_ANSI_Grave)));
  EXPECT_EQ(Str(client_.text), "⋄⋄⊢");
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
  ASSERT_TRUE(mozc::apl::SaveSettings(path_, settings).has_value());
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
  ASSERT_TRUE(mozc::apl::SaveSettings(path_, settings).has_value());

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
  const mozc::apl::LoadedSettings saved = mozc::apl::LoadSettings(path_);
  EXPECT_EQ(saved.error, "");
  settings.layout = "en-GB";
  settings.shift_right_alt = true;
  settings.prefix_key = "§";
  EXPECT_EQ(saved.settings, settings);

  // The input method picks the change up on its next activation.
  [controller_ activateServer:client_];
  EXPECT_TRUE(Handle(KeyDown(kVK_ANSI_R, kRightOption, @"®")));
  EXPECT_EQ(Str(client_.text), "⍴");
}

TEST_F(AplInputControllerTest, SettingsWindowKeepsTheGoodSettings) {
  fs::create_directories(dir_);
  std::ofstream(path_) << R"({"layout": "en-US", "shift_right_ctrl": 1, "shift_right_alt": true})";
  AplSettingsWindowController *window =
      [[AplSettingsWindowController alloc] initWithSettingsPath:path_];
  mozc::apl::Settings settings;
  settings.layout = "en-US";
  settings.shift_right_alt = true;
  EXPECT_EQ([window settingsFromControls], settings);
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
  ASSERT_TRUE(mozc::apl::SaveSettings(path_, settings).has_value());
  AplSettingsWindowController *window =
      [[AplSettingsWindowController alloc] initWithSettingsPath:path_];
  EXPECT_EQ(Str(window.layoutPopUp.titleOfSelectedItem), "Off");
  EXPECT_EQ([window settingsFromControls].layout, "");
}

}  // namespace
