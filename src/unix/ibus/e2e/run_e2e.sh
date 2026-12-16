#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# End-to-end test of the APL IME IBus engine, with podman only on the host.
#
# 1. Builds the engine, its component file and the settings dialog in the
#    image from docker/aplime_linux (as check_linux_in_container.sh does),
#    and lays them out as they install, under $APLIME_CACHE/e2e/opt/aplime
#    (with share/applications/ibus-setup-apl-ime.desktop, which a real
#    install puts in /usr/share/applications).
# 2. Runs keys.py in the image from this directory: a private ibus-daemon,
#    the engine installed read-only at /opt/aplime, the key cases (also on a
#    per-layout engine), and checks that no server process ran and that the
#    engine listened on no socket.
#
# Exits non-zero if the build or any check fails.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
BUILD_IMAGE="${APLIME_IMAGE:-localhost/aplime-linux-build:latest}"
TEST_IMAGE="${APLIME_E2E_IMAGE:-localhost/aplime-ibus-e2e:latest}"
CACHE="${APLIME_CACHE:-$HOME/.cache/aplime-check}"
PREFIX="$CACHE/e2e/opt/aplime"

podman build -q -t "$BUILD_IMAGE" "$REPO/docker/aplime_linux" > /dev/null
podman build -q -t "$TEST_IMAGE" "$HERE" > /dev/null
mkdir -p "$CACHE/home" "$CACHE/bazel" "$CACHE/e2e"

echo "=== build"
podman run --rm \
  --userns=keep-id --user "$(id -u):$(id -g)" \
  --security-opt label=disable \
  -v "$REPO:/mozc:ro" -v "$CACHE:/cache" \
  -e HOME=/cache/home -e USER=aplime -e ANDROID_NDK_HOME= \
  -w /mozc/src "$BUILD_IMAGE" bash -euo pipefail -c '
    B="bazelisk --output_user_root=/cache/bazel"
    FLAGS="--config oss_linux --lockfile_mode=off --symlink_prefix=/ --color=no --curses=no"
    T="//unix/ibus:ibus_mozc //unix/ibus:gen_mozc_xml //unix/ibus:gen_setup_desktop //unix/setup:aplime_setup"
    $B build $FLAGS $T
    root=$($B info $FLAGS execution_root 2>/dev/null)
    out=/cache/e2e/out; rm -rf "$out"; mkdir -p "$out"
    $B cquery $FLAGS --output=files "set($T)" 2>/dev/null |
      while read -r f; do cp -L "$root/$f" "$out/"; done'

rm -rf "$CACHE/e2e/opt"
install -D -m 0755 "$CACHE/e2e/out/ibus_mozc" "$PREFIX/lib/ibus-engine-aplime"
install -D -m 0755 "$CACHE/e2e/out/aplime_setup" "$PREFIX/lib/aplime-setup"
install -D -m 0644 "$CACHE/e2e/out/mozc.xml" \
  "$PREFIX/share/ibus/component/aplime.xml"
install -D -m 0644 "$CACHE/e2e/out/ibus-setup-apl-ime.desktop" \
  "$PREFIX/share/applications/ibus-setup-apl-ime.desktop"

echo "=== test"
podman run --rm \
  --userns=keep-id --user "$(id -u):$(id -g)" \
  --security-opt label=disable \
  -v "$PREFIX:/opt/aplime:ro" -v "$HERE:/e2e:ro" \
  "$TEST_IMAGE" bash /e2e/in_container.sh
