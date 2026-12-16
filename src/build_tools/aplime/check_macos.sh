#!/usr/bin/env bash
# Builds and tests the APL IME for macOS with Bazel, without Qt.
# Needs Xcode and bazelisk. See docs/build_aplime.md. Extra arguments go to
# "bazelisk test" and "bazelisk build" before the target list, e.g.
# check_macos.sh --jobs=4. $APLIME_BAZEL_STARTUP holds Bazel startup options,
# e.g. --output_user_root=/some/dir.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

# Run with "bazelisk test".
TARGETS=(
  # The APL core and its tests.
  //apl/...
  # The APL IME's input method app, and the tests of its key handling (the
  # mac key translation, and that with the core and the settings file).
  //mac:aplime_macos
  //mac:apl_key_translator_test
  //mac:apl_key_handler_test
  # Mozc's InputMethodKit frontend, until it is deleted. //mac:mozc_macos,
  # its application bundle, is left out because it bundles the Qt tools
  # from //gui.
  //mac:mozc_macos_main_lib
  # Not the server and the session (//server:mozc_server_macos,
  # //session:session_test), which the frontend still talks to on master:
  # their Japanese converter needs Xcode 16 (C++20 features that Apple clang
  # 14 lacks), and the APL IME drops them (docs/build_aplime.md).
)

# The frontend's XCTest bundles (mozc_objc_test). These are built with Bazel
# and run with "xcrun xctest" rather than "bazelisk test": Bazel's runner goes
# through "xcodebuild test-without-building", which needs testmanagerd and so
# a logged-in GUI session, and fails over ssh.
XCTESTS=(
  # The APL IME's input controller and settings window.
  //mac:apl_input_controller_test
  # Mozc's frontend.
  //mac:mozc_imk_input_controller_test
  //mac:keycode_map_test
  //mac:renderer_receiver_test
)

# shellcheck disable=SC2206
BAZEL=(bazelisk ${APLIME_BAZEL_STARTUP:-})

"${BAZEL[@]}" test --config oss_macos --test_output=errors "$@" -- "${TARGETS[@]}"
"${BAZEL[@]}" build --config oss_macos "$@" -- "${XCTESTS[@]}"

tmp="$(mktemp -d)"
trap 'rm -rf "${tmp}"' EXIT
failed=()
for target in "${XCTESTS[@]}"; do
  pkg="${target#//}"
  pkg="${pkg%%:*}"
  name="${target##*:}"
  mkdir "${tmp}/${name}"
  unzip -q "bazel-bin/${pkg}/${name}.runfiles/_main/${pkg}/${name}.zip" \
    -d "${tmp}/${name}"
  echo "=== ${target}"
  if xcrun xctest "${tmp}/${name}/${name}.xctest"; then
    echo "=== ${target} PASSED"
  else
    echo "=== ${target} FAILED"
    failed+=("${target}")
  fi
done

if ((${#failed[@]})); then
  echo "Failed XCTest bundles: ${failed[*]}" >&2
  exit 1
fi
echo "All ${#XCTESTS[@]} XCTest bundles passed."
