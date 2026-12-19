# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Build environment for the APL IME on Linux. Used by
# src/build_tools/aplime/check_linux_in_container.sh; see docs/build_aplime.md.
#
# Qt is deliberately absent: the APL IME builds without it, and a target that
# still needs Qt fails here instead of passing by accident.
FROM docker.io/library/ubuntu:26.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ gcc python3 pkg-config git curl unzip zip ca-certificates patch file \
    libibus-1.0-dev libglib2.0-dev libgtk-3-dev \
  && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL -o /usr/local/bin/bazelisk \
    https://github.com/bazelbuild/bazelisk/releases/download/v1.25.0/bazelisk-linux-amd64 \
  && chmod 0755 /usr/local/bin/bazelisk
