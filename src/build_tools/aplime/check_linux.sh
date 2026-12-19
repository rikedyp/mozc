#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Builds and tests the APL IME for Linux with Bazel, without Qt.
# See docs/build_aplime.md. Extra arguments go to "bazelisk test" before the
# target list, e.g. check_linux.sh --jobs=4. $APLIME_BAZEL_STARTUP holds
# Bazel startup options, e.g. --output_user_root=/some/dir. $APLIME_TARGETS,
# if set, replaces the target list (e.g. APLIME_TARGETS=//apl/...).
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

TARGETS=(
  # The APL core and its tests.
  //apl/...
  # The Mozc base and test libraries the frontends still use, and their
  # tests.
  //base/...
  //testing/...
  # The build tools' tests (the version file parser).
  //build_tools/...
  # The IBus frontend and its tests, and the settings dialog.
  //unix/ibus/...
  //unix/setup/...
)
if [[ -n "${APLIME_TARGETS:-}" ]]; then
  read -ra TARGETS <<< "$APLIME_TARGETS"
fi

# shellcheck disable=SC2086
exec bazelisk ${APLIME_BAZEL_STARTUP:-} test --config oss_linux --test_output=errors "$@" -- "${TARGETS[@]}"
