# How the APL IME works

This page is for developers who are new to input methods. It follows one key
press through the program, then explains the rules and the differences between
platforms. Paths are relative to `src/`.

An *input method* (or IME, input method editor) is a program that the operating
system asks about each key press before the application sees it. It can leave
the key alone, or swallow it and insert text instead. The APL IME does the
second for one kind of key press: an APL shift key held with a key that has a
glyph.

## The parts

```
  Windows              macOS                Linux
  win32/aplime/        mac/                 unix/ibus/
       \                 |                   /
        +------ the APL core (apl/) --------+
```

- The **core** (`apl/core.h`) decides what a key press does. It has no platform
  code.
- A **frontend** for each platform receives key events from the operating
  system, describes them to the core, and carries out the answer.
- A **settings window** for each platform writes a file that the frontend
  reads.

The core is compiled into each frontend. There is no server or background
helper, and the parts share nothing but the settings file.

## One key press: Right Ctrl+R to ⍴

1. **The Right Ctrl key goes down.** The frontend needs to know that it is the
   right one, because Left Ctrl+R should stay a shortcut. It never swallows
   this key press.
2. **R goes down.** The operating system hands the frontend a key event with
   the platform's own number for the key and the modifiers that are held.
3. **The frontend translates it** into an `apl::KeyInput`. The key number
   becomes a standard name for the physical key, `KeyR`, and the modifiers
   become `kRightCtrl`.

   | | Number for R | Translated in |
   |---|---|---|
   | Windows | scan code `0x13` | `win32/aplime/key_translator.cc` |
   | macOS | virtual key code `0x0F` | `mac/apl_key_translator.cc` |
   | Linux | evdev code 19 | `unix/ibus/apl_key_tracker.cc` |

   The names are the W3C
   [`KeyboardEvent.code`](https://www.w3.org/TR/uievents-code/) values.
   `base/dom_code.h` converts each platform's numbers to them.
4. **The core decides.** `Core::HandleKey()` in `apl/core.cc` checks that an
   enabled shift key is held (`IsAplShiftHeld()`), then looks up `KeyR` in the
   layout. The layout is a table built from `data/apl/en_GB.tsv`, which has
   this row:

   ```
   KeyR	⍴
   ```

   The core returns `Commit("⍴")`. For anything it does not want, it returns
   `PassThrough()`.
5. **The frontend carries it out.** It inserts `⍴` in the application and tells
   the operating system that the key press has been used. The application gets
   the text `⍴` and never sees Ctrl+R.

With Shift held too, step 4 uses the third column of the table. Right Ctrl+E is
`∊`, and Right Ctrl+Shift+E is `⍷`.

## Physical keys and the person's layout

The core looks only at *which key* was pressed, never at the character the
person's keyboard layout gives it. The glyphs therefore stay in the same places
on a UK, French or Danish keyboard, and one table serves them all.

Plain typing is the reverse. The core passes it through, so the operating
system types it with the person's own layout, including dead keys and accents.
The APL IME has no table of ordinary characters.

"Layout" therefore means two things:

- the **keyboard layout** of the operating system, which types plain text;
- the **APL layout** (`apl/layout.h`), which says which glyph is on which
  physical key. There are two, `en-GB` and `en-US`, shown as UK and US in the
  settings. They differ only in where `⊢` and `⊣` are: on `IntlBackslash`, the
  key left of Z, or on `Backslash`.

APL layouts are data. To add one, write a TSV file in `data/apl/` (the format
is described at the top of `en_GB.tsv`), embed it in `apl/BUILD.bazel`, and add
it to `Layout::Get()`, `Locales()` and `DisplayName()` in `apl/layout.cc`.

## When a chord is left alone

A chord is a key pressed while modifiers are held. The core passes it through
unless it is clearly meant for APL. It is left alone when:

- **No enabled shift key is held.** By default only Right Ctrl is enabled.
- **Other modifiers make it a shortcut.** The rules are in `IsAplShiftHeld()`:

  | Shift key | Must not be held as well |
  |---|---|
  | Left or Right Alt | the other Alt, Ctrl, Meta |
  | Left or Right Ctrl | Alt, Meta |
  | Meta (Command or Super) | Alt, Ctrl |
  | Caps Lock | Alt, Ctrl, Meta |

  Right Ctrl+Alt+R, for example, goes to the application.
- **The side is unknown.** If a frontend knows that a Ctrl or Alt is held but
  not which one, the core treats it as part of a shortcut.
- **The key has no glyph**, or has none at that level. Right Ctrl+Tab and Right
  Ctrl+Shift+R go to the application.
- **APL input is off**, because the settings name no layout, or one that the
  core does not have.

Two more cases are handled in the frontends. The Linux engine gives password
and PIN fields plain typing, and the Windows text service does nothing in
fields where Windows says that input methods are disabled.

## Settings

Each person has one settings file, `settings.json`:

| | Folder |
|---|---|
| Windows | `%USERPROFILE%\AppData\LocalLow\APL IME` |
| macOS | `~/Library/Application Support/AplIme` |
| Linux | `~/.config/aplime`, or `$XDG_CONFIG_HOME/aplime` if that is set |

On Linux, `~/.aplime` is used instead if it exists.

The file is one JSON object. These are the defaults:

```json
{
  "layout": "en-GB",
  "prefix_key": "",
  "shift_right_alt": false,
  "shift_left_alt": false,
  "shift_left_ctrl": false,
  "shift_right_ctrl": true,
  "shift_meta": false,
  "shift_caps_lock": false
}
```

The keys are the members of `struct Settings` in `apl/settings.h`, which says
what each one does. A key that is missing from the file takes its default.

All reading and writing goes through `apl/settings.h`:

- `SaveSettings()` writes a temporary file and renames it over the old one, so
  that a frontend never reads half a file. It keeps keys it does not know
  about.
- `SettingsFile::ReloadIfChanged()` reads the file again if its time or size
  has changed. The frontends call it when they are activated and when focus
  moves. That is how a change reaches running applications: the settings window
  sends no message, and nothing needs restarting.
- A missing file gives the defaults.
- A value of the wrong type, such as `"shift_meta": 1`, gives that setting its
  default and leaves the others alone. A file that is not JSON gives all the
  defaults. The next save replaces what was wrong.
- Whoever finds such an error opens the settings window, which says what is
  wrong (`SettingsFile::TakeError()`). This happens once for each time the file
  changes. On Linux and Windows the frontend runs the settings program with
  `--report-error`; the program does nothing if the file is fine by then.

The prefix key is stored and shown, but the core does not use it yet.

## Windows

The frontend is a *text service* for the Text Services Framework (TSF). It is a
DLL, `aplime_tip64.dll`, that Windows loads into every application that uses
it, so there are as many copies of the core as there are such applications.
32-bit applications need `aplime_tip32.dll`.

**Key events.** TSF asks `OnTestKeyDown()` in `win32/aplime/text_service.cc`
whether the text service wants a key, then calls `OnKeyDown()`. The glyph is
inserted in a TSF *edit session* (`InsertTextSession`). Windows reports the
left and right modifier keys separately, so nothing has to be tracked.

**Alt.** TSF does not send Alt chords to the text service in this way. When Left
or Right Alt is a shift key, the text service reserves each Alt chord that has a
glyph as a *preserved key* (`UpdatePreservedKeys()`), and TSF then calls
`OnPreservedKey()`. On layouts with AltGr, Windows also reports a false Left
Ctrl with it, which `key_translator.cc` drops.

**Caps Lock.** By the time the text service sees Caps Lock, Windows has already
switched capitals on or off. `KeepCapsLockState()` presses the key again to
switch them back.

**The Windows key** cannot be a shift key, because Windows keeps too many of
its chords. The text service ignores the setting.

**Languages.** Windows lists input methods under languages.
`TsfProfile::GetSupportedLangIds()` in `win32/base/tsf_profile.cc` names the
languages that the APL IME is registered under. Registration leaves it switched
off, so nobody is offered it under a language they do not use. It is then
switched on for each person's own languages by `aplime_settings --repair`.

**Plain typing.** Under each language, the APL IME types with that language's
keyboard. If there are several, Windows uses the one with the lowest layout
identifier. The APL IME must not be in a language's *keyboard list*
(`InstallLayoutOrTip` and `Set-WinUserLanguageList` put it there): Windows then
gives it a hidden US keyboard, and plain typing can turn US. The keyboard check
in the settings program (`win32/aplime/layout_check.cc`) finds this and repairs
it. It also warns when a shift key is one that the keyboard layout needs.

**Sandboxed applications**, such as Start search, load the text service too, but
can read the settings only if the file allows it. The settings program gives
its folder the access entry that they need (`win32/aplime/settings_acl.h`).

**Errors in the settings file.** Every application has its own copy of the text
service, and each copy finds the error. `aplime_settings --report-error`
therefore notes in the registry which version of the file it has reported, until
the person logs off, and shows each version once (`AlreadyReported()` in
`win32/aplime/settings_main.cc`). Sandboxed applications do not report errors.

## macOS

The frontend is an application, `AplIme.app`, built on InputMethodKit (IMK).
macOS starts it when it is needed. One process serves every application, and it
contains the settings window (`mac/apl_settings_window.mm`).

**Key events.** IMK creates an `AplInputController` for each application that
the person types in, and calls its `handleEvent:client:`
(`mac/apl_input_controller.mm`). The controllers share one `AplKeyHandler`,
which holds the core. The glyph is inserted with `insertText:`, and the return
value `YES` says that the key has been used.

**Left and right.** Key events usually say which side a modifier is on. When one
does not, `mac/apl_key_translator.cc` uses what it saw when the modifier key
itself was pressed.

**Keys left of 1 and Z.** On ISO keyboards, the European kind with a key left of
Z, macOS swaps the codes of the key left of 1 and the key left of Z. The
controller asks which kind of keyboard an event came from, and
`mac/apl_key_translator.cc` swaps them back.

**Command.** A chord that is a menu shortcut in the application goes to the menu
before the input method, so it does not type a glyph.

**Plain typing.** While an input method is selected, macOS keeps the keyboard
layout that was selected before it. To type APL over Canadian French, select
Canadian French, then APL IME.

**The input source.** The application registers itself with the system when it
is run with `--register` (`mac/apl_main.mm`). Its input source ID is its bundle
identifier, `com.dyalog.inputmethod.AplIme`.

## Linux

The frontend is an *engine* for [IBus](https://github.com/ibus/ibus),
`ibus-engine-aplime`. The application sends key events to `ibus-daemon`, which
passes them to the engine over D-Bus. IBus starts one engine process for the
desktop session.

**Key events.** `AplEngine::ProcessKeyEvent()` in `unix/ibus/apl_engine.cc`
receives each press and release. It inserts a glyph with `CommitText()` and
returns `true`, or returns `false` to leave the key to the application.

**Left and right.** IBus says that Ctrl is held, but not which one.
`AplKeyTracker` watches the modifier keys go down and up to find out. It also
forgets a key when IBus says the modifier is no longer held, because a release
can be missed while focus moves.

**Settings.** The settings dialog is a separate GTK program, `aplime-setup`
(`unix/setup/`).

### One engine per layout

A Linux desktop has a list of input sources, each with its own keyboard layout.
So that an APL source can replace an ordinary one, the APL IME offers an engine
for each layout. They all run the same code; only the layout that IBus sets for
plain typing differs.

- `apl-ime`, shown as "English (APL IME)" with the symbol ⍺, keeps whichever
  layout is active.
- `apl-ime:<layout>` and `apl-ime:<layout>:<variant>`, such as `apl-ime:ca` and
  `apl-ime:ca:multix`, set that layout. There is one for each XKB layout and
  variant in `/usr/share/X11/xkb/rules/evdev.xml` that has a language. Braille
  has none and is left out.

`unix/ibus/xkb_layouts.h` reads that file and makes the names. GNOME shows an
engine as "language (long name)", so each long name is the rest of the layout's
description and then "APL": "French (Canada, APL)", or "French (Canadian, CSA,
APL)". The symbol is the layout's short code, such as `frᴬᴾᴸ`. Desktops store the
engine names in people's settings, so the names must not change.

**How IBus finds them.** The component file, `aplime.xml`, tells IBus to run
`ibus-engine-aplime --xml` for the list. IBus keeps the answer in a cache. It
asks again when `ibus-daemon` starts after a component file or `evdev.xml` has
changed, or when you run `ibus write-cache`.

**Preferences.** GNOME's Preferences button opens
`ibus-setup-<engine name up to the first ':'>.desktop` from
`/usr/share/applications`, and not the engine's `<setup>` program. The packages
therefore install `ibus-setup-apl-ime.desktop`. The engine also puts a
"Preferences…" item in the input source menu.

**Caps Lock** cannot be a shift key here, because an input method cannot stop it
locking capitals.

## Where to look

| To change | Look in |
|---|---|
| which chords count as APL | `apl/core.cc` |
| where the glyphs are | `data/apl/` |
| a setting | `apl/settings.h`, `apl/settings.cc`, then each settings window |
| the Windows languages | `win32/base/tsf_profile.cc` |
| the Linux engine list | `unix/ibus/xkb_layouts.cc` |
| the names and paths used by the Linux and macOS builds | `config.bzl` |

See [Building the APL IME](build_aplime.md) for how to build and test a change,
and [Packaging](packaging.md) for the installers.
