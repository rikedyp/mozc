#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Runs inside the private D-Bus session (see in_container.sh). Besides the
# key cases in keys.py, checks that the APL IME ran as one process: no
# server, no other process of ours, and no socket that the engine listens on.
set -uo pipefail
ENGINE=/opt/aplime/lib/ibus-engine-aplime
fail=0

# Inodes of the listening Unix sockets (flag __SO_ACCEPTCON).
listening() { awk 'NR > 1 && $4 == "00010000" { print $7 }' /proc/net/unix | sort -u; }

ibus-daemon -d --cache=refresh --panel disable
sleep 3
ibus list-engine > /tmp/engines
if ! grep -q -E '^ +apl-ime - ' /tmp/engines; then
  echo "FAIL: the apl-ime engine is not registered"
  exit 1
fi
# One engine per XKB layout and variant, from evdev.xml.
layout_engines=$(grep -c -E '^ +apl-ime:' /tmp/engines || true)
echo "per-layout engines: $layout_engines"
for name in apl-ime:ca apl-ime:ca:multix apl-ime:us apl-ime:gb; do
  if ! grep -q -E "^ +$name - " /tmp/engines; then
    echo "FAIL: the $name engine is not registered"
    exit 1
  fi
done
if [ "$layout_engines" -lt 300 ]; then
  echo "FAIL: expected an engine per layout, found $layout_engines"
  exit 1
fi
listening > /tmp/listening.before

python3 /e2e/keys.py || fail=1

echo "--- one process"
engine_pids=$(pgrep -f "^$ENGINE --ibus" || true)
if [ "$(echo "$engine_pids" | wc -w)" -ne 1 ]; then
  echo "FAIL: expected one engine process, found: ${engine_pids:-none}"
  fail=1
fi
ps -eo pid=,ppid=,args= | while read -r pid ppid args; do
  case "$args" in *aplime*|*mozc*) echo "process $pid (parent $ppid): $args";; esac
done
others=$(ps -eo pid=,args= | grep -E 'aplime|mozc' | grep -v -E "$ENGINE|grep|session.sh|/e2e/" || true)
if [ -n "$others" ]; then
  echo "FAIL: processes of ours other than the engine:"
  echo "$others"
  fail=1
fi
for pid in $engine_pids; do
  children=$(pgrep -P "$pid" || true)
  if [ -n "$children" ]; then
    echo "FAIL: the engine started child processes: $children"
    fail=1
  fi
done

echo "--- no listening socket"
listening > /tmp/listening.after
new=$(comm -13 /tmp/listening.before /tmp/listening.after)
if [ -n "$new" ]; then
  echo "FAIL: new listening Unix sockets since ibus-daemon started (inodes): $new"
  awk 'NR > 1 && $4 == "00010000"' /proc/net/unix
  fail=1
fi
for pid in $engine_pids; do
  for fd in /proc/"$pid"/fd/*; do
    target=$(readlink "$fd" || true)
    case "$target" in
      socket:\[*\])
        inode=${target#socket:[}; inode=${inode%]}
        if grep -qx "$inode" /tmp/listening.after; then
          echo "FAIL: the engine listens on socket $inode"
          fail=1
        fi
        echo "engine fd $(basename "$fd"): $target (connected, not listening)";;
    esac
  done
done
if ss -xlp 2>/dev/null | grep -q -E 'aplime|mozc'; then
  echo "FAIL: ss shows a listening socket of ours:"
  ss -xlp | grep -E 'aplime|mozc'
  fail=1
fi

ibus exit > /dev/null 2>&1
if [ "$fail" -eq 0 ]; then echo "E2E PASSED"; else echo "E2E FAILED"; fi
exit "$fail"
