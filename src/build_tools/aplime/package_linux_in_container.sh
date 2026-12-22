#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Runs package_linux.sh in a rootless podman (or docker) container built from
# docker/aplime_linux_package/Dockerfile (Ubuntu 24.04, the oldest
# distribution the packages support), so that the host needs only podman.
# The packages are for the host's architecture; they are written to
# $APLIME_PACKAGE_DIR (default: out/packages in the repository). Bazel's
# state lives in $APLIME_CACHE (default ~/.cache/aplime-package). Arguments
# go to package_linux.sh.
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
IMAGE="${APLIME_PACKAGE_IMAGE:-localhost/aplime-linux-package:latest}"
CACHE="${APLIME_CACHE:-$HOME/.cache/aplime-package}"
OUT="${APLIME_PACKAGE_DIR:-$REPO/out/packages}"
ENGINE="${APLIME_CONTAINER_ENGINE:-$(command -v podman || command -v docker)}"

"$ENGINE" build -q -t "$IMAGE" "$REPO/docker/aplime_linux_package" >/dev/null
mkdir -p "$CACHE/home" "$CACHE/bazel" "$OUT"

USER_ARGS=(--user "$(id -u):$(id -g)")
if [[ "$(basename "$ENGINE")" == podman ]]; then
  USER_ARGS=(--userns=keep-id "${USER_ARGS[@]}")
fi

# --lockfile_mode=off and --symlink_prefix=/ keep Bazel from writing into the
# read-only source tree.
exec "$ENGINE" run --rm "${USER_ARGS[@]}" \
  --security-opt label=disable \
  -v "$REPO:/mozc:ro" \
  -v "$CACHE:/cache" \
  -v "$OUT:/out" \
  -e HOME=/cache/home -e USER=aplime -e ANDROID_NDK_HOME= \
  -e APLIME_BAZEL_STARTUP=--output_user_root=/cache/bazel \
  -e APLIME_PACKAGE_DIR=/out \
  "$IMAGE" \
  /mozc/src/build_tools/aplime/package_linux.sh \
    --lockfile_mode=off --symlink_prefix=/ --color=no --curses=no "$@"
