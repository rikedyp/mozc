#!/usr/bin/env bash
# Builds and tests the APL IME for Linux with Bazel, without Qt.
# See docs/build_aplime.md. Extra arguments go to "bazelisk test" before the
# target list, e.g. check_linux.sh --jobs=4. $APLIME_BAZEL_STARTUP holds
# Bazel startup options, e.g. --output_user_root=/some/dir.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

TARGETS=(
  # The APL core and its tests.
  //apl/...
  # The IBus frontend and its tests.
  //unix/ibus/...
  # The server, which the frontend still talks to on master.
  //server:mozc_server
  //session:session_test
)

# shellcheck disable=SC2086
exec bazelisk ${APLIME_BAZEL_STARTUP:-} test --config oss_linux --test_output=errors "$@" -- "${TARGETS[@]}"
