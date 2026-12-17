#!/usr/bin/env bash
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Builds the APL IME's macOS installer, aplime-<version>-macos.pkg, in
# $APLIME_PACKAGE_DIR (default: ../out/packages, beside src/). The app is
# universal (Apple silicon and Intel) and installs in /Library/Input Methods.
# See docs/build_aplime.md.
#
# Unsigned by default: the app keeps the ad-hoc signature Bazel gives it.
# These variables turn on signing and notarisation:
#   APLIME_MAC_APP_IDENTITY        "Developer ID Application: ..." identity
#                                  in the keychain, to sign the app
#   APLIME_MAC_INSTALLER_IDENTITY  "Developer ID Installer: ..." identity, to
#                                  sign the .pkg
#   APLIME_MAC_NOTARY_PROFILE      notarytool keychain profile (see
#                                  "xcrun notarytool store-credentials"), to
#                                  notarise and staple the signed .pkg
#
# Extra arguments go to "bazelisk build"; $APLIME_BAZEL_STARTUP holds Bazel
# startup options.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
SRC="$PWD"

VERSION="$(python3 build_tools/aplime/aplime_version.py)"
MIN_OS="$(sed -n 's/^MACOS_MIN_OS_VER = "\(.*\)"$/\1/p' config.bzl)"
BUNDLE_ID="$(sed -n 's/^APLIME_MACOS_BUNDLE_ID = "\(.*\)"$/\1/p' config.bzl)"
OUT="${APLIME_PACKAGE_DIR:-$SRC/../out/packages}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# shellcheck disable=SC2206  # startup options are split on purpose
BAZEL=(bazelisk ${APLIME_BAZEL_STARTUP:-})
# shellcheck disable=SC2054  # the comma is part of the flag
FLAGS=(--config oss_macos -c opt --macos_cpus=arm64,x86_64)
"${BAZEL[@]}" build "${FLAGS[@]}" "$@" -- //mac:aplime_macos
ZIP="$("${BAZEL[@]}" cquery "${FLAGS[@]}" "$@" --output=files \
  //mac:aplime_macos 2>/dev/null)"

# The payload: what goes in /Library/Input Methods.
ROOT="$WORK/root"
mkdir -p "$ROOT"
ditto -x -k "$ZIP" "$ROOT"
APP="$ROOT/AplIme.app"
EXE="$APP/Contents/MacOS/AplIme"
archs="$(lipo -archs "$EXE")"
echo "AplIme architectures: $archs"
for arch in arm64 x86_64; do
  [[ " $archs " == *" $arch "* ]] || { echo "AplIme lacks $arch" >&2; exit 1; }
done

if [[ -n "${APLIME_MAC_APP_IDENTITY:-}" ]]; then
  codesign --force --options runtime --timestamp \
    --sign "$APLIME_MAC_APP_IDENTITY" "$APP"
elif ! codesign --verify "$APP" 2>/dev/null; then
  # Apple silicon runs only signed code; ad-hoc is enough on this Mac.
  codesign --force --sign - "$APP"
fi
codesign --verify --strict "$APP"

# Not relocatable: Installer would otherwise "upgrade" another copy with the
# same bundle ID wherever it is (e.g. a developer's ~/Library/Input
# Methods) instead of installing in /Library/Input Methods.
pkgbuild --analyze --root "$ROOT" "$WORK/component.plist" > /dev/null
plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/component.plist"
plutil -replace 0.BundleOverwriteAction -string upgrade "$WORK/component.plist"

mkdir -p "$WORK/pkgs"
pkgbuild --quiet --root "$ROOT" --component-plist "$WORK/component.plist" \
  --install-location "/Library/Input Methods" \
  --scripts mac/installer/scripts \
  --identifier "$BUNDLE_ID" --version "$VERSION" \
  "$WORK/pkgs/AplIme.pkg"

sed -e "s/@VERSION@/$VERSION/" -e "s/@MIN_OS@/$MIN_OS/" \
  mac/installer/distribution.xml > "$WORK/distribution.xml"
PKG="$OUT/aplime-$VERSION-macos.pkg"
SIGN=()
if [[ -n "${APLIME_MAC_INSTALLER_IDENTITY:-}" ]]; then
  SIGN=(--sign "$APLIME_MAC_INSTALLER_IDENTITY" --timestamp)
fi
productbuild --quiet --distribution "$WORK/distribution.xml" \
  --package-path "$WORK/pkgs" --resources mac/installer/resources \
  ${SIGN[@]+"${SIGN[@]}"} "$PKG"

if [[ -n "${APLIME_MAC_NOTARY_PROFILE:-}" ]]; then
  if [[ -z "${APLIME_MAC_INSTALLER_IDENTITY:-}" ]]; then
    echo "Notarising needs a signed package: set APLIME_MAC_INSTALLER_IDENTITY" >&2
    exit 1
  fi
  xcrun notarytool submit "$PKG" --keychain-profile "$APLIME_MAC_NOTARY_PROFILE" --wait
  xcrun stapler staple "$PKG"
fi

echo "Package: $PKG"
