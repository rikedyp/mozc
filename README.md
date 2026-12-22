# APL IME

The APL IME is an input method for typing APL glyphs on Windows, macOS and
Linux. Hold an **APL shift key**, press another key, and the glyph on that key
is typed into the application you are using. Everything else you type works as
before, with your own keyboard layout.

It is published by Dyalog Ltd. and works in any application, with any APL.

## Type your first glyph

1. [Install](#install) the APL IME and choose it as your input method:
   - **Windows**: press Win+Space and choose **APL IME**.
   - **macOS**: choose **APL IME** in the input menu in the menu bar.
   - **Linux**: add an APL input source in your desktop's keyboard settings,
     then switch to it. On GNOME, Super+Space switches.
2. Hold **Right Ctrl** and press **R**. You get `⍴`.
3. Hold **Right Ctrl** and **Shift** and press **E**. You get `⍷`.

If your keyboard has no Right Ctrl key, as on Mac laptops, choose another
[shift key](#shift-keys) in the [settings](#settings).

## Where the glyphs are

This is the UK arrangement. The keys are named as on a UK keyboard, and `\` is
the key to the left of Z.

```
Key            `  1  2  3  4  5  6  7  8  9  0  -  =
Shift key      ⋄  ¨  ¯  <  ≤  =  ≥  >  ≠  ∨  ∧  ×  ÷
  and Shift    ⌺  ⌶  ⍫  ⍒  ⍋  ⌽  ⍉  ⊖  ⍟  ⍱  ⍲  !  ⌹

Key            Q  W  E  R  T  Y  U  I  O  P  [  ]
Shift key      ?  ⍵  ∊  ⍴  ~  ↑  ↓  ⍳  ○  *  ←  →
  and Shift          ⍷     ⍨        ⍸  ⍥  ⍣  ⍞  ⍬

Key            A  S  D  F  G  H  J  K  L  ;  '
Shift key      ⍺  ⌈  ⌊  _  ∇  ∆  ∘  '  ⎕  ⍎  ⍕
  and Shift             ⍛        ⍤  ⌸  ⌷  ≡  ≢

Key            \  Z  X  C  V  B  N  M  ,  .  /
Shift key      ⊢  ⊂  ⊃  ∩  ∪  ⊥  ⊤  |  ⍝  ⍀  ⌿
  and Shift    ⊣  ⊆                    ⍪  ⍙  ⍠
```

The US arrangement differs in one place: `⊢` and `⊣` are on the `\` key at the
end of the top letter row, because US keyboards have no key to the left of Z.

The glyphs belong to the physical keys, not to the letters printed on them. On
a French AZERTY keyboard, `⍵` is on the key labelled Z, which is where W is on
a UK keyboard. Choosing UK or US moves only `⊢` and `⊣`; it does not change the
keyboard layout you type ordinary text with.

## Shift keys

Only Right Ctrl is on at first. You can turn on any combination of these:

| Key | Windows | macOS | Linux |
|---|:---:|:---:|:---:|
| Right Ctrl (Right Control on a Mac) | yes | yes | yes |
| Right Alt or AltGr (Right Option on a Mac) | yes | yes | yes |
| Left Ctrl (Left Control on a Mac) | yes | yes | yes |
| Left Alt (Left Option on a Mac) | yes | yes | yes |
| Super (Command on a Mac), either side | no | yes | yes |
| Caps Lock, held down | yes | no | no |

A shift key takes over its combinations with the keys that have a glyph:

- With **Left Ctrl**, shortcuts such as Ctrl+C type a glyph instead.
- With **Left Alt**, so do Alt+letter menu shortcuts.
- With **AltGr**, you lose the characters your layout types with AltGr on
  those keys, such as `€` on a UK keyboard.
- With **Command**, a combination that is also a menu shortcut goes to the
  application's menu first.
- With **Caps Lock**, the key no longer locks capitals.

Combinations with keys that have no glyph, such as Ctrl+Tab, still work.

## Install

There is no release yet. When there is one, its installers will be on the
[releases page](https://github.com/rikedyp/mozc/releases). Until then you can
[build the APL IME](docs/build_aplime.md) and
[its installers](docs/packaging.md) yourself, or, if you are signed in to
GitHub, download the installers of a recent "APL IME packages" run from the
[Actions page](https://github.com/rikedyp/mozc/actions).

These builds are not signed. macOS blocks an unsigned input method that was
downloaded from the internet, so on a Mac you need to build it yourself.

| | Needs | Installer |
|---|---|---|
| Windows | Windows 11 on a 64-bit Intel or AMD processor | `aplime-<version>-windows-x64-setup.exe` |
| macOS | macOS 12 or later, Apple silicon or Intel | `aplime-<version>-macos.pkg` |
| Linux | IBus, on Ubuntu 24.04 or later, Debian 13 or current Fedora | `.deb` or `.rpm`, for x86-64 or ARM64 |

**Windows.** Run the setup program as an administrator. It switches the APL IME
on for the languages in your keyboard settings, so it appears in Win+Space
under each of them. Other people who use the computer get it when they next
sign in. Applications that are already open may need restarting.

**macOS.** Run the package as an administrator. If macOS asks whether to allow
the input method, allow it. Other accounts add it in System Settings ›
Keyboard › Input Sources.

**Linux.** Install the package, then log out and in again, or run
`ibus restart`. Add an APL input source in your keyboard settings:

- There is one for each keyboard layout, listed under the layout's language,
  such as "French (Canada, APL)". It can replace your ordinary input source,
  because it types plain text with the same layout.
- "English (APL IME)" keeps whichever layout is active.

## Settings

Open the settings from:

- **Windows**: the APL IME's icon (⍺) in the taskbar, or "APL IME Settings" in
  the Start menu.
- **macOS**: Preferences in the input menu, while the APL IME is selected.
- **Linux**: Preferences in the input source menu, or in GNOME's keyboard
  settings.

You can choose the UK or US key positions and the shift keys. There is also a
box for a prefix key, which is saved but does nothing yet. A change applies
when you next move to another window or text field.

On Windows, the settings also check your keyboard setup. If the APL IME is
missing from Win+Space, or types plain text with the US layout, press
**Repair**.

## Known limits

- Glyphs can be typed only with a shift key. Typing them with a prefix key,
  such as a backtick, is [not available yet](https://github.com/rikedyp/mozc/issues/4).
- Some keyboard layouts use Right Ctrl for characters of their own, for example
  Canadian Multilingual Standard. Choose another shift key there.
- **Windows**: if one language has several keyboards, the APL IME always types
  plain text with the same one of them. To use APL with each keyboard, put each
  under its own language.
- **Windows**: there is no version for Windows on ARM.
- **Windows**: the APL IME cannot be installed alongside Mozc, because both
  register under the same identifiers. They also share a settings folder.
- **macOS**: plain text follows the keyboard layout you selected last. To
  change it, choose the layout in the input menu, then choose APL IME again.
- **Linux**: password fields get plain text only, and only IBus is supported.

Please report problems in the
[issue tracker](https://github.com/rikedyp/mozc/issues).

## For developers

- [How the APL IME works](docs/how_it_works.md)
- [Building, testing and installing by hand](docs/build_aplime.md)
- [Making the installers](docs/packaging.md)
- [Contributing](CONTRIBUTING.md)

## Licence

The APL IME is released under the [BSD 3-Clause License](LICENSE). It is built
on [Mozc](https://github.com/google/mozc), Google's open-source input method.

Code from Mozc is copyright Google Inc.; code written for the APL IME is
copyright Dyalog Ltd. Each source file's header says which.
[src/base/dom_code_data.inc](src/base/dom_code_data.inc) comes from Chromium
and keeps its own notice. Libraries that Bazel fetches at build time are under
their own licences;
[credits_en.html](src/data/installer/credits_en.html) lists those that ship in
the APL IME.
