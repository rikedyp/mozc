APL IME (work in progress)
==========================

> [!WARNING]
> This repository is a work-in-progress **input method editor (IME) for Dyalog
> APL**, based on a fork of [Mozc](https://github.com/google/mozc). It is not
> ready for general use yet.

The plan for the project is in
[discussion #11](https://github.com/rikedyp/mozc/discussions/11).

Current status
--------------

APL glyphs can be typed with a **shifting key**: you hold an APL shift key and
press a character key, and the IME commits the APL glyph for that physical key.
Glyphs come from the Dyalog keyboard layouts. Layouts are looked up by physical
key position, so they work whatever the OS keyboard layout is.

* **Layouts:** en-GB (the default) and en-US.
* **Shift keys:** set in `Config.apl_config`. Any combination of AltGr
  (Right Alt), Right Ctrl, Left Ctrl and Meta (Windows/Super) can be enabled.
  AltGr and Right Ctrl are on by default.

### Windows

* Registers as a text service under English (United Kingdom) as
  **APL IME (UK)**, and opens on activation.
* **Right Ctrl** is the shift key that works. A Windows text service runs on
  the US layout whatever language it is registered for. On that layout Right
  Alt is a plain Alt, and Alt chords never reach the text service, so AltGr
  cannot be the shift key yet.

### Linux (IBus)

* Registers with IBus as component `org.freedesktop.IBus.AplIme` with a single
  `apl-ime` engine (**APL IME**). It has its own server binary
  (`aplime_server`), profile directory and install prefix (`/opt/aplime` by
  default), so it can be installed next to Mozc.
* AltGr, Left/Right Ctrl and Meta all work as shift keys. Chords with a key
  that isn't enabled, or with more than one modifier held, are left alone, so
  desktop shortcuts keep working.

Not done yet: macOS, other locales, picking the layout from the
OS, a settings UI, and the prefix (e.g. backtick) input method. See the plan
for the full roadmap.

The rest of this README is the upstream Mozc README.

---

[Mozc - a Japanese Input Method Editor designed for multi-platform](https://github.com/google/mozc)
===================================

Copyright 2010-2026 Google LLC

Mozc is a Japanese Input Method Editor (IME) designed for multi-platform such as
Android OS, Apple macOS, Chromium OS, GNU/Linux and Microsoft Windows.  This
OpenSource project originates from
[Google Japanese Input](http://www.google.com/intl/ja/ime/).

Mozc is not an officially supported Google product.

Build Status
------------

| Linux | Windows | macOS | Android lib |
|:-----:|:-------:|:-----:|:-----------:|
| [![Linux](https://github.com/google/mozc/actions/workflows/linux.yaml/badge.svg)](https://github.com/google/mozc/actions/workflows/linux.yaml) | [![Windows](https://github.com/google/mozc/actions/workflows/windows.yaml/badge.svg)](https://github.com/google/mozc/actions/workflows/windows.yaml) | [![macOS](https://github.com/google/mozc/actions/workflows/macos.yaml/badge.svg)](https://github.com/google/mozc/actions/workflows/macos.yaml) | [![Android lib](https://github.com/google/mozc/actions/workflows/android.yaml/badge.svg)](https://github.com/google/mozc/actions/workflows/android.yaml) |


What's Mozc?
------------
For historical reasons, the project name *Mozc* has two different meanings:

1. Internal code name of Google Japanese Input that is still commonly used
   inside Google.
2. Project name to release a subset of Google Japanese Input in the form of
   source code under OSS license without any warranty nor user support.

In this repository, *Mozc* means the second definition unless otherwise noted.

Detailed differences between Google Japanese Input and Mozc are described in [About Branding](docs/about_branding.md).

For policies on vocabulary and conversion results, see
[Vocabulary Policy](VOCABULARY_POLICY.md).

Build Instructions
------------------

* [How to build Mozc for Android](docs/build_mozc_for_android.md): for Android library (`libmozc.so`)
* [How to build Mozc for Linux](docs/build_mozc_for_linux.md): for Linux desktop
* [How to build Mozc for macOS](docs/build_mozc_in_osx.md): for macOS build
* [How to build Mozc for Windows](docs/build_mozc_in_windows.md): for Windows

Release Plan
------------

tl;dr. **There is no stable version.**

As described in [About Branding](docs/about_branding.md) page, Google does
not promise any official QA for OSS Mozc project.  Because of this,
Mozc does not have a concept of *Stable Release*.  Instead we change version
number every time when we introduce non-trivial change.  If you are
interested in packaging Mozc source code, or developing your own products
based on Mozc, feel free to pick up any version.  They should be equally
stable (or equally unstable) in terms of no official QA process.

[Release History](docs/release_history.md) page may have additional
information and useful links about recent changes.

License
-------

All Mozc code written by Google is released under
[The BSD 3-Clause License](http://opensource.org/licenses/BSD-3-Clause).
For third party code under [src/third_party](src/third_party) directory,
see each sub directory to find the copyright notice.  Note also that
outside [src/third_party](src/third_party) following directories contain
third party code.

### [src/data/dictionary_oss/](src/data/dictionary_oss)
Mixed.
See [src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)

### [src/data/test/dictionary/](src/data/test/dictionary)
The same as [src/data/dictionary_oss/](src/data/dictionary_oss).
See [src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)

### [src/data/test/stress_test/](src/data/test/stress_test)
Public Domain.  See the comment in
[src/data/test/stress_test/sentences.txt](src/data/test/stress_test/sentences.txt)
