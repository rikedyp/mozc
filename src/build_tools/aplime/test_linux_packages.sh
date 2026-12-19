#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Installs the APL IME's Linux packages on each supported distribution, in
# podman (or docker) containers, and checks that they work there:
#
#   test_linux_packages.sh [<package dir>]   (default: out/packages)
#
# On each distribution: IBus is installed and its registry cache written
# first, as on a desktop that already uses IBus. Then the package is
# installed, and the script checks that every library the binaries need is
# there, that a fresh ibus-daemon (default cache mode) lists the APL
# engines, and that the package removes cleanly. On Fedora it then runs the
# IBus end-to-end test (unix/ibus/e2e) against the installed package.
#
# Set APLIME_TEST_IMAGES to test other images, e.g.
# APLIME_TEST_IMAGES="docker.io/library/debian:13".
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
PKGS="$(cd "${1:-$REPO/out/packages}" && pwd)"
ENGINE="${APLIME_CONTAINER_ENGINE:-$(command -v podman || command -v docker)}"
VERSION="$(python3 "$REPO/src/build_tools/aplime/aplime_version.py")"

case "$(uname -m)" in
  x86_64) DEB="aplime_${VERSION}_amd64.deb"; RPM="aplime-${VERSION}-1.x86_64.rpm" ;;
  aarch64) DEB="aplime_${VERSION}_arm64.deb"; RPM="aplime-${VERSION}-1.aarch64.rpm" ;;
  *) echo "unsupported architecture $(uname -m)" >&2; exit 1 ;;
esac

IMAGES=(
  docker.io/library/ubuntu:24.04
  docker.io/library/ubuntu:26.04
  docker.io/library/debian:13
  registry.fedoraproject.org/fedora:44
  registry.fedoraproject.org/fedora:45
)
if [[ -n "${APLIME_TEST_IMAGES:-}" ]]; then
  read -ra IMAGES <<< "$APLIME_TEST_IMAGES"
fi

# Runs as root in the container; $1 is "deb" or "rpm".
# shellcheck disable=SC2016
SMOKE='
set -euo pipefail
kind=$1 pkg=$2
if [[ $kind == deb ]]; then
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq ibus dbus-daemon procps > /dev/null
  install_pkg() { apt-get install -y -qq "/pkgs/$pkg" > /dev/null; }
  remove_pkg() { apt-get purge -y -qq aplime > /dev/null; }
else
  dnf -y -q install ibus dbus-daemon procps-ng > /dev/null
  install_pkg() { dnf -y -q install "/pkgs/$pkg" > /dev/null; }
  remove_pkg() { dnf -y -q remove aplime > /dev/null; }
fi
engines() {
  dbus-run-session -- bash -c "ibus-daemon -d --panel disable; sleep 3; ibus list-engine" |
    grep -c -E "^ +apl-ime(:| )" || true
}
# The registry cache as a desktop that already uses IBus has it.
before=$(engines)
install_pkg
for f in /opt/aplime/lib/ibus-engine-aplime /opt/aplime/lib/aplime-setup; do
  if ldd "$f" | grep "not found"; then echo "FAIL: $f lacks libraries"; exit 1; fi
done
after=$(engines)
echo "APL engines listed by ibus: before install $before, after $after"
if [[ $before -ne 0 || $after -lt 300 ]]; then
  echo "FAIL: ibus does not list the APL engines after install"; exit 1
fi
grep -q "^Exec=/opt/aplime/lib/aplime-setup" \
  /usr/share/applications/ibus-setup-apl-ime.desktop
remove_pkg
left=$(find /opt/aplime /usr/share/ibus/component/aplime.xml \
  /usr/share/applications/ibus-setup-apl-ime.desktop 2>/dev/null || true)
if [[ -n $left ]]; then echo "FAIL: left behind after removal: $left"; exit 1; fi
echo PASS
'

fail=0
for image in "${IMAGES[@]}"; do
  case "$image" in
    *fedora*|*opensuse*) kind=rpm pkg="$RPM" ;;
    *) kind=deb pkg="$DEB" ;;
  esac
  echo "=== $image ($pkg)"
  if ! "$ENGINE" run --rm --security-opt label=disable -v "$PKGS:/pkgs:ro" \
      "$image" bash -c "$SMOKE" smoke "$kind" "$pkg"; then
    echo "FAIL: $image"
    fail=1
  fi
done

# The end-to-end key test, against the package installed on Fedora: install
# it as root, then run the test as an ordinary user, as a desktop would.
echo "=== end-to-end test on the installed $RPM"
E2E="$REPO/src/unix/ibus/e2e"
"$ENGINE" build -q -t localhost/aplime-ibus-e2e:latest "$E2E" > /dev/null
if ! "$ENGINE" run --rm --security-opt label=disable \
    -v "$PKGS:/pkgs:ro" -v "$E2E:/e2e:ro" localhost/aplime-ibus-e2e:latest \
    bash -c "dnf -y -q install /pkgs/$RPM > /dev/null && useradd -m aplime &&
             runuser -u aplime -- bash /e2e/in_container.sh"; then
  echo "FAIL: end-to-end test"
  fail=1
fi
exit $fail
