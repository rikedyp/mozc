# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# A desktop-less IBus for the APL IME end-to-end test (run_e2e.sh): a private
# ibus-daemon on a private D-Bus session, driven from Python.
FROM registry.fedoraproject.org/fedora:45
RUN dnf -y install ibus python3-gobject dbus-daemon procps-ng iproute util-linux && \
    dnf clean all
