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
  (Right Alt), Left Alt, Right Ctrl, Left Ctrl, Meta (Command/Super) and
  Caps Lock can be enabled. Right Ctrl is on by default. Meta is not offered
  on Windows, which keeps too many Windows-key chords for itself. Caps Lock
  is held like the others, and no longer locks capitals while it is a shift
  key; it is offered on Windows only.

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
* AltGr, Left Alt, Left/Right Ctrl and Meta all work as shift keys. Caps
  Lock does not: an input method cannot stop the key locking capitals.
  Chords with a key that isn't enabled, or with more than one modifier held,
  are left alone, so desktop shortcuts keep working.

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

* [Building the APL IME](docs/build_aplime.md): for Linux, macOS and Windows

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

The APL IME is released under
[The BSD 3-Clause License](LICENSE). Code from Mozc is copyright Google Inc.;
code written for the APL IME is copyright Dyalog Ltd. Each source file's
header says which.

[src/base/dom_code_data.inc](src/base/dom_code_data.inc) comes from Chromium
and keeps its own notice. Libraries that Bazel fetches at build time are under
their own licences;
[src/data/installer/credits_en.html](src/data/installer/credits_en.html) lists
those that ship in the APL IME.
