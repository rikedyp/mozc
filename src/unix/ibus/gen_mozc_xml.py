# -*- coding: utf-8 -*-
# Copyright 2010-2021, Google Inc.
# Copyright 2026, Dyalog Ltd.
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

"""Pre-generate XML data of ibus-mozc engines.

We don't support --xml command line option in the ibus-engines-mozc command
since it could make start-up time of ibus-daemon slow when XML cache of the
daemon in ~/.cache/ibus/bus/ is not ready or is expired.
"""

import optparse
import os
import sys

# A dictionary from --branding to a product name which is embedded into the
# properties above.
# APL IME: the OSS branding is still called 'Mozc' in the build files, but the
# product that IBus sees is 'APL IME'.
PRODUCT_NAMES = {
    'Mozc': 'APL IME',
    'GoogleJapaneseInput': 'Google Japanese Input',
}

CPP_HEADER = """// Copyright 2010 Google Inc. All Rights Reserved.

#ifndef %s
#define %s

#include <cstddef>

namespace {"""

CPP_FOOTER = """}  // namespace
#endif  // %s"""

# APL IME: the XKB rules registry that unix/ibus/xkb_layouts.h reads.
XKB_RULES_PATH = '/usr/share/X11/xkb/rules/evdev.xml'

XDG_CURRENT_DESKTOP_URL = 'https://specifications.freedesktop.org/desktop-entry-spec/desktop-entry-spec-latest.html#recognized-keys'


def GetXmlElement(key, value):
  if key == 'composition_mode':
    return '  <!-- %s : %s -->' % (key, value)
  return '  <%s>%s</%s>' % (key, value, key)


def ReadVersion(version_file):
  """Returns MAJOR.MINOR.BUILD_OSS from mozc_version.txt, or 0.0.0."""
  if not version_file:
    return '0.0.0'
  values = {}
  with open(version_file, encoding='utf-8') as f:
    for line in f:
      key, _, value = line.strip().partition('=')
      values[key] = value
  return '%s.%s.%s' % (values['MAJOR'], values['MINOR'], values['BUILD_OSS'])


def OutputXml(component, ibus_mozc_path):
  """Outputs a XML data for ibus-daemon.

  Args:
    component: A dictionary from a property name to a property value of the
      ibus-mozc component. For example, {'name': 'com.google.IBus.Mozc'}.
    ibus_mozc_path: A path to ibus-engine-mozc.
  """
  print('<component>')
  for key, value in component.items():
    print(GetXmlElement(key, value))
  print('  <engines exec="%s --xml" />' % ibus_mozc_path)
  # APL IME: the engine lists one engine per keyboard layout in this file.
  # IBus runs the command above only when it rebuilds its registry cache, and
  # it rebuilds the cache when an observed path changes.
  print('  <observed-paths>')
  print('    <path>%s</path>' % XKB_RULES_PATH)
  print('  </observed-paths>')
  print('</component>')

  print("""
<!-- Settings of <engines> and <layout> are stored in ibus_config.textproto -->
<!-- under the user configuration directory, which is either of: -->
<!-- * $XDG_CONFIG_HOME/aplime/ibus_config.textproto -->
<!-- * $HOME/.config/aplime/ibus_config.textproto -->
<!-- * $HOME/.aplime/ibus_config.textproto -->
<!-- `ibus write-cache; ibus restart` might be necessary to apply changes. -->
""")


def OutputSetupDesktop(product_name, setup_path):
  """Outputs ibus-setup-apl-ime.desktop.

  GNOME Settings' Preferences button for an IBus engine opens
  ibus-setup-<engine name up to the first ':'>.desktop, not the engine's
  <setup>. Every engine of the APL IME is named apl-ime or apl-ime:...
  """
  print('[Desktop Entry]')
  print('Type=Application')
  print('Name=%s Preferences' % product_name)
  print('Comment=Set up the %s' % product_name)
  print('Exec=%s' % setup_path)
  print('Icon=input-keyboard')
  print('NoDisplay=true')
  print('StartupNotify=true')


def OutputCppVariable(prefix, key, value):
  print('const char k%s%s[] = "%s";' % (prefix, key.capitalize(), value))


def OutputCpp(component, engine_common):
  """Outputs a C++ header file for mozc/unix/ibus/main.cc.

  Args:
    component: A dictionary from a property name to a property value of the
      ibus-mozc component. For example, {'name': 'com.google.IBus.Mozc'}.
    engine_common: A dictionary from a property name to a property value that
      are commonly used in all engines. For example, {'language': 'ja'}.
  """
  guard_name = 'MOZC_UNIX_IBUS_MAIN_H_'
  print(CPP_HEADER % (guard_name, guard_name))
  for key, value in component.items():
    OutputCppVariable('Component', key, value)
  for key, value in engine_common.items():
    OutputCppVariable('Engine', key, value)

  print(CPP_FOOTER % guard_name)


def main():
  """The main function."""
  parser = optparse.OptionParser(usage='Usage: %prog [options]')
  parser.add_option(
      '--output_cpp',
      action='store_true',
      dest='output_cpp',
      default=False,
      help='If specified, output a C++ header. Otherwise, output XML.',
  )
  parser.add_option(
      '--output_setup_desktop',
      action='store_true',
      dest='output_setup_desktop',
      default=False,
      help='If specified, output the desktop file of the settings dialog.',
  )
  parser.add_option(
      '--branding',
      dest='branding',
      default=None,
      help='GoogleJapaneseInput for the official build. Otherwise, Mozc.',
  )
  parser.add_option(
      '--ibus_mozc_path',
      dest='ibus_mozc_path',
      default='',
      help='The absolute path of ibus_mozc executable.',
  )
  parser.add_option(
      '--ibus_mozc_icon_path',
      dest='ibus_mozc_icon_path',
      default='',
      help='The absolute path of ibus_mozc icon.',
  )
  parser.add_option(
      '--setup_path',
      dest='setup_path',
      default='',
      help='The absolute path of the settings dialog, or empty for none.',
  )
  parser.add_option(
      '--server_dir',
      dest='server_dir',
      default='',
      help='The absolute directory path to be installed the server executable.',
  )
  parser.add_option(
      '--version_file',
      dest='version_file',
      default='',
      help='mozc_version.txt, for the component version.',
  )
  options, unused_args = parser.parse_args()

  product_name = PRODUCT_NAMES[options.branding]
  ibus_mozc_path = options.ibus_mozc_path
  ibus_mozc_icon_path = options.ibus_mozc_icon_path

  # Information to generate <component> part of mozc.xml.
  # APL IME: the component name is also the D-Bus name the engine requests, so
  # it must differ from upstream's 'com.google.IBus.Mozc' for both products to
  # be registered with one ibus-daemon.
  component = {
      'name': 'org.freedesktop.IBus.AplIme',
      'description': product_name + ' Component',
      'exec': ibus_mozc_path + ' --ibus',
      'version': ReadVersion(options.version_file),
      'author': 'Dyalog Ltd.',
      'license': 'BSD-3-Clause',
      'homepage': 'https://www.dyalog.com/',
      'textdomain': 'ibus-aplime',
  }

  engine_common = {
      'description': product_name + ' (APL Input Method)',
      'language': 'en',
      'icon': ibus_mozc_icon_path,
      # Make sure that the property key 'InputMode' matches to the property name
      # specified to |ibus_property_new| in unix/ibus/property_handler.cc
      'icon_prop_key': 'InputMode',
      # APL IME: the settings dialog (unix/setup), opened from Preferences.
      'setup': options.setup_path,
  }

  if options.output_setup_desktop:
    OutputSetupDesktop(product_name, options.setup_path)
  elif options.output_cpp:
    OutputCpp(component, engine_common)
  else:
    OutputXml(component, ibus_mozc_path)
  return 0


if __name__ == '__main__':
  sys.exit(main())
