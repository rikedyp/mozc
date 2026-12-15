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

#include "apl/default_config.h"

#include "protocol/config.pb.h"
#include "testing/gunit.h"

namespace mozc {
namespace apl {
namespace {

TEST(DefaultConfigTest, FillsMissingAplConfig) {
  config::Config config;
  EXPECT_TRUE(ApplyDefaultAplConfig(&config));
  ASSERT_TRUE(config.has_apl_config());
  EXPECT_EQ(config.apl_config().layout(), "en-GB");
  // The shift keys keep their proto defaults: AltGr and Right Ctrl.
  EXPECT_TRUE(config.apl_config().shift_altgr());
  EXPECT_FALSE(config.apl_config().shift_left_ctrl());
  EXPECT_TRUE(config.apl_config().shift_right_ctrl());

  // A second call changes nothing.
  EXPECT_FALSE(ApplyDefaultAplConfig(&config));
}

TEST(DefaultConfigTest, KeepsExplicitlyDisabledLayout) {
  config::Config config;
  config.mutable_apl_config()->set_layout("");
  EXPECT_FALSE(ApplyDefaultAplConfig(&config));
  EXPECT_EQ(config.apl_config().layout(), "");
}

TEST(DefaultConfigTest, KeepsUserShiftKeys) {
  config::Config config;
  config.mutable_apl_config()->set_shift_left_ctrl(true);
  EXPECT_FALSE(ApplyDefaultAplConfig(&config));
  EXPECT_FALSE(config.apl_config().has_layout());
  EXPECT_TRUE(config.apl_config().shift_left_ctrl());
}

}  // namespace
}  // namespace apl
}  // namespace mozc
