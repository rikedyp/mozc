// Copyright 2010-2021, Google Inc.
// Copyright 2026, Dyalog Ltd.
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

#include "base/win32/win_font_test_helper.h"

// skip all unless _WIN32
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <iterator>
#include <string>

namespace mozc {
namespace {

HANDLE g_font_handle_ = nullptr;

// Bazel sets these for tests:
// https://bazel.build/reference/test-encyclopedia
std::filesystem::path TestFontPath() {
  const wchar_t* srcdir = ::_wgetenv(L"TEST_SRCDIR");
  const wchar_t* workspace = ::_wgetenv(L"TEST_WORKSPACE");
  if (srcdir == nullptr || workspace == nullptr) {
    return std::filesystem::path();
  }
  return std::filesystem::path(srcdir) / workspace /
         "data/test/renderer/win32/mozc_test_font.ttf";
}

}  // namespace

// static
bool WinFontTestHelper::Initialize() {
  if (g_font_handle_ != nullptr) {
    return true;
  }
  std::ifstream file(TestFontPath(), std::ios::binary);
  std::string font((std::istreambuf_iterator<char>(file)),
                   std::istreambuf_iterator<char>());
  if (font.empty()) {
    std::cerr << "Cannot read the test font" << std::endl;
    return false;
  }
  // The system copies the font.
  DWORD num_font = 0;
  g_font_handle_ = ::AddFontMemResourceEx(
      font.data(), static_cast<DWORD>(font.size()), nullptr, &num_font);
  if (g_font_handle_ == nullptr) {
    std::cerr << "AddFontMemResourceEx failed" << std::endl;
    return false;
  }
  return true;
}

// static
void WinFontTestHelper::Uninitialize() {
  if (g_font_handle_ != nullptr) {
    ::RemoveFontMemResourceEx(g_font_handle_);
    g_font_handle_ = nullptr;
  }
}

// static
std::string WinFontTestHelper::GetTestFontName() { return "MozcTestFont"; }

}  // namespace mozc

#endif  // _WIN32
