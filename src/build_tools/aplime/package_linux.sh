#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Builds the APL IME's Linux packages: a .deb and an .rpm for the machine's
# architecture (amd64/x86_64 or arm64/aarch64), in $APLIME_PACKAGE_DIR
# (default: ../out/packages, beside src/). See docs/build_aplime.md.
#
# Run it where the binaries should be built: the oldest distribution the
# packages support, because they need that glibc or newer.
# package_linux_in_container.sh runs it in docker/aplime_linux_package
# (Ubuntu 24.04). It needs dpkg-dev (dpkg-deb, dpkg-shlibdeps) and rpm
# (rpmbuild) besides the build packages.
#
# Extra arguments go to "bazelisk build"; $APLIME_BAZEL_STARTUP holds Bazel
# startup options.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
SRC="$PWD"

VERSION="$(python3 build_tools/aplime/aplime_version.py)"
OUT="${APLIME_PACKAGE_DIR:-$SRC/../out/packages}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# The install paths are compiled into the engine and the component file
# (config.bzl): the files must go exactly there.
PREFIX=/opt/aplime
TARGETS=(
  //unix/ibus:ibus_mozc
  //unix/ibus:gen_mozc_xml
  //unix/ibus:gen_setup_desktop
  //unix/setup:aplime_setup
)
# shellcheck disable=SC2206  # startup options are split on purpose
BAZEL=(bazelisk ${APLIME_BAZEL_STARTUP:-})
FLAGS=(--config oss_linux -c opt)
"${BAZEL[@]}" build "${FLAGS[@]}" "$@" -- "${TARGETS[@]}"
BIN="$("${BAZEL[@]}" info "${FLAGS[@]}" "$@" bazel-bin 2>/dev/null)"

# One staged tree, wrapped by both package formats.
STAGE="$WORK/stage"
install -D -m 0755 "$BIN/unix/ibus/ibus_mozc" "$STAGE$PREFIX/lib/ibus-engine-aplime"
install -D -m 0755 "$BIN/unix/setup/aplime_setup" "$STAGE$PREFIX/lib/aplime-setup"
install -D -m 0644 data/images/aplime_icon_128.png \
  "$STAGE$PREFIX/share/ibus-aplime/product_icon.png"
# IBus reads components from /usr/share/ibus/component only.
install -D -m 0644 "$BIN/unix/ibus/mozc.xml" \
  "$STAGE/usr/share/ibus/component/aplime.xml"
# GNOME Settings opens the Preferences of engine "apl-ime:..." through this
# file in /usr/share/applications.
install -D -m 0644 "$BIN/unix/ibus/ibus-setup-apl-ime.desktop" \
  "$STAGE/usr/share/applications/ibus-setup-apl-ime.desktop"
install -D -m 0644 ../LICENSE "$STAGE/usr/share/doc/aplime/copyright"
install -D -m 0644 data/installer/credits_en.html \
  "$STAGE/usr/share/doc/aplime/credits_en.html"
strip --strip-unneeded "$STAGE$PREFIX/lib/ibus-engine-aplime" \
  "$STAGE$PREFIX/lib/aplime-setup"

SUMMARY="APL input method for IBus"
DESCRIPTION="Types APL glyphs on any keyboard layout: hold an APL shift key
(Right Ctrl by default) and press a key. Adds an APL input source for each
keyboard layout to IBus, e.g. \"French (Canada, APL)\"."
MAINTAINER="Dyalog Ltd. <support@dyalog.com>"
URL="https://www.dyalog.com/"

# --- .deb
DEB_ARCH="$(dpkg --print-architecture)"
DEB="$WORK/deb"
cp -a "$STAGE" "$DEB"
mkdir -p "$DEB/DEBIAN" "$WORK/shlibs/debian"
# dpkg-shlibdeps turns the binaries' libraries into package dependencies
# (e.g. libgtk-3-0t64 (>= 3.24)); it wants a debian/control to run in.
printf 'Source: aplime\n\nPackage: aplime\nArchitecture: any\n' \
  > "$WORK/shlibs/debian/control"
SHLIBS="$(cd "$WORK/shlibs" && dpkg-shlibdeps -O --warnings=0 \
  "$DEB$PREFIX/lib/ibus-engine-aplime" "$DEB$PREFIX/lib/aplime-setup")"
SHLIBS="${SHLIBS#shlibs:Depends=}"
{
  echo "Package: aplime"
  echo "Version: $VERSION"
  echo "Architecture: $DEB_ARCH"
  echo "Maintainer: $MAINTAINER"
  echo "Installed-Size: $(du -sk --exclude=DEBIAN "$DEB" | cut -f1)"
  echo "Depends: ibus, $SHLIBS"
  echo "Section: utils"
  echo "Priority: optional"
  echo "Homepage: $URL"
  echo "Description: $SUMMARY"
  sed 's/^/ /' <<< "$DESCRIPTION"
} > "$DEB/DEBIAN/control"
dpkg-deb --root-owner-group -Zxz --build "$DEB" \
  "$OUT/aplime_${VERSION}_${DEB_ARCH}.deb" > /dev/null

# --- .rpm
RPM_ARCH="$(uname -m)"
RPMTOP="$WORK/rpm"
mkdir -p "$RPMTOP/SPECS"
cat > "$RPMTOP/SPECS/aplime.spec" <<EOF
Name: aplime
Version: $VERSION
Release: 1
Summary: $SUMMARY
License: BSD-3-Clause
URL: $URL
Vendor: Dyalog Ltd.
Packager: $MAINTAINER
# rpmbuild adds the libraries' sonames (e.g. libgtk-3.so.0()(64bit)).
Requires: ibus

%global debug_package %{nil}
%global _build_id_links none
%global __os_install_post %{nil}

%description
$DESCRIPTION

%install
cp -a "$STAGE/." %{buildroot}/

%files
%dir /usr/share/doc/aplime
%license /usr/share/doc/aplime/copyright
%doc /usr/share/doc/aplime/credits_en.html
$PREFIX
/usr/share/ibus/component/aplime.xml
/usr/share/applications/ibus-setup-apl-ime.desktop
EOF
rpmbuild --quiet -bb --target "$RPM_ARCH" \
  --define "_topdir $RPMTOP" \
  --define "_rpmdir $RPMTOP/RPMS" \
  --define "_build_name_fmt %%{NAME}-%%{VERSION}-%%{RELEASE}.%%{ARCH}.rpm" \
  "$RPMTOP/SPECS/aplime.spec"
cp "$RPMTOP/RPMS/aplime-$VERSION-1.$RPM_ARCH.rpm" "$OUT/"

echo "Packages in $OUT:"
ls -1 "$OUT"/aplime[_-]"$VERSION"[_-]*
