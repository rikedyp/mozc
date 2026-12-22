#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Runs check_linux.sh in a rootless podman container built from
# docker/aplime_linux/Dockerfile, so that the host needs only podman.
# The source tree is mounted read-only; Bazel's state lives in
# $APLIME_CACHE (default ~/.cache/aplime-check). Arguments, and
# $APLIME_TARGETS, go to check_linux.sh.
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
IMAGE="${APLIME_IMAGE:-localhost/aplime-linux-build:latest}"
CACHE="${APLIME_CACHE:-$HOME/.cache/aplime-check}"

podman build -q -t "$IMAGE" "$REPO/docker/aplime_linux" >/dev/null
mkdir -p "$CACHE/home" "$CACHE/bazel"

# --lockfile_mode=off and --symlink_prefix=/ keep Bazel from writing into the
# read-only source tree.
exec podman run --rm \
  --userns=keep-id --user "$(id -u):$(id -g)" \
  --security-opt label=disable \
  -v "$REPO:/mozc:ro" \
  -v "$CACHE:/cache" \
  -e HOME=/cache/home -e USER=aplime -e ANDROID_NDK_HOME= \
  -e APLIME_BAZEL_STARTUP=--output_user_root=/cache/bazel \
  -e APLIME_TARGETS="${APLIME_TARGETS:-}" \
  "$IMAGE" \
  /mozc/src/build_tools/aplime/check_linux.sh \
    --lockfile_mode=off --symlink_prefix=/ --color=no --curses=no "$@"
