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

// The APL input method app: an InputMethodKit server that runs the APL core
// in process, and its settings window. Nothing else of ours runs. Run with
// an argument, it manages its own input source and exits:
//   --register    make the input source known to the system and enable it
//   --select      --register, then make it the current input source
//   --disable     disable the input source (it stays registered until the
//                 bundle is deleted)
//   --status      print what the system knows about the input source

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>

#include <cstdio>
#include <cstring>

#import "mac/apl_input_controller.h"

namespace {

// Kept for the life of the process.
IMKServer *gServer = nil;

NSString *Describe(id value) {
  if (value == nil) {
    return @"(none)";
  }
  if ([value isKindOfClass:[NSArray class]]) {
    return [(NSArray *)value componentsJoinedByString:@","];
  }
  return [value description];
}

// Input sources whose bundle is this one, enabled or not.
NSArray *OwnInputSources() {
  NSString *bundleID = [[NSBundle mainBundle] bundleIdentifier];
  if (bundleID == nil) {
    return @[];
  }
  NSDictionary *filter = @{(__bridge NSString *)kTISPropertyBundleID : bundleID};
  NSArray *sources =
      CFBridgingRelease(TISCreateInputSourceList((__bridge CFDictionaryRef)filter, true));
  return sources ?: @[];
}

int PrintStatus() {
  NSBundle *bundle = [NSBundle mainBundle];
  printf("bundle: %s\nbundle id: %s\n", [[bundle bundlePath] UTF8String],
         [[bundle bundleIdentifier] UTF8String]);
  NSArray *sources = OwnInputSources();
  printf("input sources of this bundle: %lu\n", (unsigned long)[sources count]);
  for (id object in sources) {
    TISInputSourceRef source = (__bridge TISInputSourceRef)object;
    auto get = ^NSString *(CFStringRef key) {
      return Describe((__bridge id)TISGetInputSourceProperty(source, key));
    };
    printf("- id: %s\n  name: %s\n  category: %s\n  type: %s\n  enabled: %s\n"
           "  enable capable: %s\n  selected: %s\n  select capable: %s\n"
           "  ASCII capable: %s\n  languages: %s\n  icon: %s\n",
           [get(kTISPropertyInputSourceID) UTF8String],
           [get(kTISPropertyLocalizedName) UTF8String],
           [get(kTISPropertyInputSourceCategory) UTF8String],
           [get(kTISPropertyInputSourceType) UTF8String],
           [get(kTISPropertyInputSourceIsEnabled) UTF8String],
           [get(kTISPropertyInputSourceIsEnableCapable) UTF8String],
           [get(kTISPropertyInputSourceIsSelected) UTF8String],
           [get(kTISPropertyInputSourceIsSelectCapable) UTF8String],
           [get(kTISPropertyInputSourceIsASCIICapable) UTF8String],
           [get(kTISPropertyInputSourceLanguages) UTF8String],
           [get(kTISPropertyIconImageURL) UTF8String]);
  }
  TISInputSourceRef current = TISCopyCurrentKeyboardInputSource();
  if (current != nullptr) {
    printf("current input source: %s\n",
           [Describe((__bridge id)TISGetInputSourceProperty(current, kTISPropertyInputSourceID))
               UTF8String]);
    CFRelease(current);
  }
  return [sources count] > 0 ? 0 : 1;
}

int Register(bool select) {
  NSURL *url = [[NSBundle mainBundle] bundleURL];
  const OSStatus registered = TISRegisterInputSource((__bridge CFURLRef)url);
  printf("TISRegisterInputSource(%s): %d\n", [[url path] UTF8String], (int)registered);
  int result = (registered == noErr) ? 0 : 1;
  NSArray *sources = OwnInputSources();
  if ([sources count] == 0) {
    printf("the system lists no input source for this bundle\n");
    return 1;
  }
  for (id object in sources) {
    TISInputSourceRef source = (__bridge TISInputSourceRef)object;
    const OSStatus enabled = TISEnableInputSource(source);
    printf("TISEnableInputSource: %d\n", (int)enabled);
    if (enabled != noErr) {
      result = 1;
    }
    if (select) {
      const OSStatus selected = TISSelectInputSource(source);
      printf("TISSelectInputSource: %d\n", (int)selected);
      if (selected != noErr) {
        result = 1;
      }
    }
  }
  return result;
}

int Disable() {
  int result = 0;
  for (id object in OwnInputSources()) {
    const OSStatus disabled = TISDisableInputSource((__bridge TISInputSourceRef)object);
    printf("TISDisableInputSource: %d\n", (int)disabled);
    if (disabled != noErr) {
      result = 1;
    }
  }
  return result;
}

}  // namespace

int main(int argc, char *argv[]) {
  @autoreleasepool {
    if (argc > 1) {
      if (strcmp(argv[1], "--status") == 0) {
        return PrintStatus();
      }
      if (strcmp(argv[1], "--register") == 0 || strcmp(argv[1], "--select") == 0) {
        const int result = Register(strcmp(argv[1], "--select") == 0);
        PrintStatus();
        return result;
      }
      if (strcmp(argv[1], "--disable") == 0) {
        const int result = Disable();
        PrintStatus();
        return result;
      }
      // Anything else (e.g. -psn_... from the launcher) is ignored.
    }

    NSBundle *bundle = [NSBundle mainBundle];
    NSString *connectionName = [bundle objectForInfoDictionaryKey:@"InputMethodConnectionName"];
    if (connectionName == nil || [bundle bundleIdentifier] == nil) {
      NSLog(@"APL IME: not run from its application bundle");
      return 1;
    }
    // The connection to the client applications. The controller class is
    // named by InputMethodServerControllerClass in Info.plist; referring to
    // it here keeps the linker from dropping it.
    [AplInputController class];
    gServer = [[IMKServer alloc] initWithName:connectionName
                             bundleIdentifier:[bundle bundleIdentifier]];
    if (gServer == nil) {
      NSLog(@"APL IME: IMKServer failed to initialize");
      return 1;
    }
    NSLog(@"APL IME: started, connection %@", connectionName);
    [[NSApplication sharedApplication] run];
  }
  return 0;
}
