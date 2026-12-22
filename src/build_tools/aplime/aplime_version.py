#!/usr/bin/env python3
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

"""Prints the APL IME's version, MAJOR.MINOR.BUILD_OSS from version.bzl.

The packaging scripts of all three platforms use it, so the version is set
in one place.
"""

import os
import re
import sys


def main() -> None:
  path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..',
                      'version.bzl')
  with open(path, encoding='utf-8') as f:
    values = dict(re.findall(r'^(MAJOR|MINOR|BUILD_OSS) = (\d+)$', f.read(),
                             re.MULTILINE))
  try:
    print('%s.%s.%s' % (values['MAJOR'], values['MINOR'], values['BUILD_OSS']))
  except KeyError as e:
    sys.exit('version.bzl has no %s' % e)


if __name__ == '__main__':
  main()
