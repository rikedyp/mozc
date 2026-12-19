# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Build environment for the APL IME's Linux packages. Used by
# src/build_tools/aplime/package_linux_in_container.sh; see
# docs/build_aplime.md.
#
# Ubuntu 24.04 is the oldest distribution the packages support, so building
# here keeps the binaries' glibc and libstdc++ requirements at its versions
# (glibc 2.39), which newer Ubuntu releases, Debian 13 (and Raspberry Pi OS
# based on it) and current Fedora also have. The image builds for amd64 and
# arm64 alike.
FROM docker.io/library/ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ gcc python3 pkg-config git curl unzip zip ca-certificates patch file \
    libibus-1.0-dev libglib2.0-dev libgtk-3-dev \
    dpkg-dev rpm binutils \
  && rm -rf /var/lib/apt/lists/*
RUN arch="$(dpkg --print-architecture)" \
  && curl -fsSL -o /usr/local/bin/bazelisk \
    "https://github.com/bazelbuild/bazelisk/releases/download/v1.25.0/bazelisk-linux-${arch}" \
  && chmod 0755 /usr/local/bin/bazelisk
