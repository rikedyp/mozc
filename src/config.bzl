# Copyright 2010-2021, Google Inc.
# All rights reserved.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are
# met:
#
#     * Redistributions of source code must retain the above copyright
# notice, this list of conditions and the following disclaimer.
#     * Redistributions in binary form must reproduce the above
# copyright notice, this list of conditions and the following disclaimer
# in the documentation and/or other materials provided with the
# distribution.
#     * Neither the name of Google Inc. nor the names of its
# contributors may be used to endorse or promote products derived from
# this software without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
# A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
# DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
# THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

# Tips: the following git command makes git assume this file unchanged.
# % git update-index --assume-unchanged config.bzl
#
# The following command reverts it.
# % git update-index --no-assume-unchanged config.bzl

BRANDING = "Mozc"

BAZEL_TOOLS_PREFIX = "@bazel_tools"

LINUX_MOZC_BROWSER_COMMAND = "/usr/bin/xdg-open"

# APL IME: every Linux install path hangs off this one prefix, so that this
# build can be installed next to a distribution's Mozc (which owns
# /usr/lib/mozc or /usr/libexec/mozc, /usr/share/ibus-mozc, ...) without
# sharing a single file with it. The paths are compiled into the binaries.
# The prefix must be an absolute, canonical path (no symlink components): the
# client refuses to talk to a server whose /proc/<pid>/exe differs from
# LINUX_MOZC_SERVER_DIR + "/aplime_server".
# For a per-user install, set this to e.g. "/home/<user>/.local/opt/aplime".
APLIME_LINUX_PREFIX = "/opt/aplime"

# APL IME: name of the per-user profile directory on Linux
# ($XDG_CONFIG_HOME/<name>, or legacy $HOME/.<name>). Upstream Mozc uses
# "mozc"; the IPC key file, lock files, config and ibus_config.textproto all
# live there, so a distinct name is what keeps the two products apart.
LINUX_MOZC_PROFILE_DIR_NAME = "aplime"

LINUX_MOZC_ICONS_DIR = APLIME_LINUX_PREFIX + "/share/icons"
LINUX_MOZC_SERVER_DIR = APLIME_LINUX_PREFIX + "/lib"
LINUX_MOZC_DOCUMENT_DIR = LINUX_MOZC_SERVER_DIR + "/documents"
IBUS_COMPONENT_DIR = "/usr/share/ibus/component"
IBUS_MOZC_INSTALL_DIR = APLIME_LINUX_PREFIX + "/share/ibus-aplime"
IBUS_MOZC_ICON_PATH = IBUS_MOZC_INSTALL_DIR + "/product_icon.png"
IBUS_MOZC_PATH = APLIME_LINUX_PREFIX + "/lib/ibus-engine-aplime"

# The settings dialog (//unix/setup:aplime_setup), named as the engine's
# <setup> in the IBus component.
LINUX_APLIME_SETUP_PATH = APLIME_LINUX_PREFIX + "/lib/aplime-setup"
EMACS_MOZC_CLIENT_DIR = "/usr/share/emacs/site-lisp/emacs-mozc"
EMACS_MOZC_HELPER_DIR = "/usr/bin"

MACOS_BUNDLE_ID_PREFIX = "org.mozc.inputmethod.Japanese"

# APL IME: identity of the macOS input method (//mac:aplime_macos). The
# bundle identifier is also its input source ID. It keeps Apple's
# ".inputmethod." convention for input method bundles and differs from
# Mozc's (MACOS_BUNDLE_ID_PREFIX), so the two can be installed side by side.
APLIME_MACOS_BUNDLE_ID = "com.dyalog.inputmethod.AplIme"

# APL IME: name of the per-user profile directory on macOS, in
# ~/Library/Application Support. Upstream Mozc uses "Mozc"; the settings file
# (config1.db) lives there.
APLIME_MACOS_PROFILE_DIR_NAME = "AplIme"
MACOS_MIN_OS_VER = "12.0"

# identity for codesign. The value passed to the --sign option of the codesign command.
#
# pseudo identity for local development
# '-' means pseudo identity.
# https://github.com/bazelbuild/rules_apple/blob/3.5.1/apple/internal/codesigning_support.bzl#L42
# https://developer.apple.com/documentation/security/seccodesignatureflags/1397793-adhoc
MACOS_CODESIGN_IDENTITY_PSEUDO = "-"

# identity for continuous testing build
MACOS_CODESIGN_IDENTITY_TESTING = MACOS_CODESIGN_IDENTITY_PSEUDO

# identyty for external release build
MACOS_CODESIGN_IDENTITY_RELEASE = MACOS_CODESIGN_IDENTITY_PSEUDO

# identity for installer codesign
MACOS_CODESIGN_IDENTITY_INSTALLER_TESTING = MACOS_CODESIGN_IDENTITY_PSEUDO
MACOS_CODESIGN_IDENTITY_INSTALLER_RELEASE = MACOS_CODESIGN_IDENTITY_PSEUDO

# keychain for installer codesign
MACOS_KEYCHAIN_INSTALLER_TESTING = ""
MACOS_KEYCHAIN_INSTALLER_RELEASE = ""

## Qt path for macOS
# The paths are the default paths of Qt 6.5.2 installed by "make install".
#
# If MOZC_QT_PATH env var is specified, it is used for MACOS_QT_PATH instead.
#
# For Linux, Qt paths are managed by pkg_config_repository in WORKSPACE.bazel.
MACOS_QT_PATH = "/usr/local/Qt-6.5.2"
