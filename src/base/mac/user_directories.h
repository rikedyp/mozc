// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#ifndef MOZC_BASE_MAC_USER_DIRECTORIES_H_
#define MOZC_BASE_MAC_USER_DIRECTORIES_H_

#include <string>

namespace mozc {
namespace mac {

// Returns "~/Library/Application Support", or an empty string on failure.
std::string GetApplicationSupportDirectory();

// Returns "~/Library/Logs", or an empty string on failure.
std::string GetLogsDirectory();

}  // namespace mac
}  // namespace mozc

#endif  // MOZC_BASE_MAC_USER_DIRECTORIES_H_
