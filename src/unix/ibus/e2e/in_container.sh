#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Runs inside the e2e image (see run_e2e.sh), with the APL IME installed
# read-only at /opt/aplime. Starts a private ibus-daemon on a private D-Bus
# session and runs keys.py against it.
set -euo pipefail
export HOME=/tmp/h
mkdir -p "$HOME/.config" "$HOME/component"
# run_e2e.sh mounts a staged tree with the component under /opt/aplime;
# test_linux_packages.sh installs the package, which puts it in IBus's own
# component directory.
if [[ -f /opt/aplime/share/ibus/component/aplime.xml ]]; then
  cp /opt/aplime/share/ibus/component/aplime.xml "$HOME/component/"
  export IBUS_COMPONENT_PATH="/usr/share/ibus/component:$HOME/component"
fi
dbus-run-session -- bash /e2e/session.sh 2>&1 | grep -v '^dbus-daemon\['
