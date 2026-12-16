# Building the APL IME

One command per platform builds the APL IME with Bazel and runs its tests.
None of them needs Qt: the Qt settings tool and the Qt candidate window are
not part of the APL IME.

The commands are run from `src/`. Each script passes any extra arguments to
`bazelisk test`, before its list of targets.

## Linux

With podman installed, nothing else is needed on the host:

```sh
build_tools/aplime/check_linux_in_container.sh
```

This builds the image in `docker/aplime_linux/` (Ubuntu 26.04, GCC, IBus and
GTK 3 headers, no Qt) and runs `build_tools/aplime/check_linux.sh` in it with
the source tree mounted read-only. Bazel's state is kept in
`~/.cache/aplime-check`; set `APLIME_CACHE` to put it elsewhere.

On a host that already has the packages listed in the Dockerfile and
`bazelisk`, run the script directly:

```sh
build_tools/aplime/check_linux.sh
```

To build and test only some targets, set `APLIME_TARGETS`, e.g.
`APLIME_TARGETS=//apl/... build_tools/aplime/check_linux_in_container.sh`.

### End-to-end test of the IBus engine

```sh
unix/ibus/e2e/run_e2e.sh
```

This builds the IBus engine, its component file and the settings dialog in
the same image, installs them read-only at `/opt/aplime` in a second image
(`unix/ibus/e2e/Dockerfile`: Fedora with IBus), and starts a private
`ibus-daemon` there. `keys.py` then sends key events through IBus and
checks what the engine commits, changing the settings file between groups of
cases; one group runs on a per-layout engine (`apl-ime:ca`). It also checks
the names, languages and layouts of a few engines as IBus lists them, and
the "Preferences…" item the engine registers (without activating it). The
test fails if any of them fails, if any process of ours other than the
engine ran, if the engine started a child process, or if it listened on a
socket.

### IBus engines and input sources

The engine lists its IBus engines itself (`ibus-engine-aplime --xml`), which
IBus runs only when it rebuilds its registry cache: at `ibus-daemon` start
when a component file or an observed path has changed since the cache was
written (installing `aplime.xml` changes the component directory), or on
`ibus write-cache`. The component observes
`/usr/share/X11/xkb/rules/evdev.xml`, so an update of xkeyboard-config also
refreshes the list at the next start.

- `apl-ime` ("English (APL IME)", symbol ⍺) keeps whichever layout is
  active. It comes from `~/.config/aplime/ibus_config.textproto`; entries
  written there are listed first and win over generated ones of the same
  name.
- One engine per XKB layout and variant in evdev.xml that has a language
  (Braille has none and is left out), named `apl-ime:<layout>` or
  `apl-ime:<layout>:<variant>`, e.g. `apl-ime:ca:multix`. The names are
  stored in the desktop's input source settings, so they must not change.
  Each declares its layout, its language as IBus's own `xkb:` engines do
  (ISO 639-1 where there is one, e.g. `fr`), the longname "<rest of the
  layout description>, APL" and the symbol "<short code>ᴬᴾᴸ". GNOME labels
  an engine "<language> (<longname>)", so the Canadian French layout shows
  as "French (Canada, APL)" and the CSA one as "French (Canadian, CSA, APL)"
  (see `unix/ibus/xkb_layouts.h`).

On GNOME the APL entries can replace the plain layouts in Settings ›
Keyboard › Input Sources: with two layouts, add their two APL entries and
remove the plain ones; Super+Space then switches between them and both type
APL. The lock screen and password fields get plain typing.

GNOME Settings' Preferences button opens
`ibus-setup-<engine name up to the first ':'>.desktop`, not the engine's
`<setup>`, so `//unix/ibus:gen_setup_desktop` makes
`ibus-setup-apl-ime.desktop`, which must be installed in
`/usr/share/applications`; a package (`//unix:package` does not yet) must
ship it. The engine also offers "Preferences…" in the input source menu.

## macOS

You need Xcode (14.3 is enough) and
[bazelisk](https://github.com/bazelbuild/bazelisk) on `PATH`. Bazelisk
downloads the Bazel version named in `src/.bazeliskrc`. Then run:

```sh
build_tools/aplime/check_macos.sh
```

Bazel keeps its state in `~/Library/Caches/bazel` by default. To put it
elsewhere, pass a startup option through `APLIME_BAZEL_STARTUP`, e.g.
`APLIME_BAZEL_STARTUP=--output_user_root=$HOME/aplime-bazel`.

The script builds the APL IME's input method app (`//mac:aplime_macos`) and
runs the tests of the APL core and of the app's key handling with
`bazelisk test`. It also builds Mozc's InputMethodKit frontend
(`//mac:mozc_macos_main_lib`) until that is deleted. It then builds the
XCTest bundles (the APL IME's input controller and settings window, and
Mozc's frontend) and runs them with `xcrun xctest`. Bazel's own test runner
for those bundles goes through `xcodebuild`, which needs a logged-in GUI
session and fails over ssh; `xcrun xctest` works in both.

### Installing the input method

The app is `AplIme.app`, bundle identifier `com.dyalog.inputmethod.AplIme`,
which is also its input source ID. It is one process: the InputMethodKit
server runs the APL core itself and has the settings window inside it. It
needs no admin rights; it goes in the user's own `~/Library/Input Methods`.
Run this in Terminal while logged in to the Mac: over ssh with nobody logged
in, the input source registers but the system does not enable it.

```sh
mkdir -p ~/Library/Input\ Methods
unzip -o "$(bazelisk cquery --config oss_macos --output=files //mac:aplime_macos 2>/dev/null)" \
  -d ~/Library/Input\ Methods
~/Library/Input\ Methods/AplIme.app/Contents/MacOS/AplIme --register
```

The first `--register` opens a dialog asking to enable the third-party
input method; until it is accepted the input source stays disabled and
`--select` fails with -50. Then choose APL IME in the input menu (or run the
app with `--select`).
`--status` prints what the system knows about the input source. The input
menu's Preferences item opens the settings window. The settings are in
`~/Library/Application Support/AplIme/config1.db`; the input method reads
them again whenever it is activated, e.g. when an application gains focus.

Plain typing follows the keyboard layout the person selected last: macOS
keeps it under an input method. To type APL over Canadian French, select
Canadian French in the input menu, then APL IME. With Command as the APL
shift key, a chord that is also one of the application's menu shortcuts
(e.g. Command+R in TextEdit) goes to the menu first.

To remove it:

```sh
~/Library/Input\ Methods/AplIme.app/Contents/MacOS/AplIme --disable
pkill -f 'Input Methods/AplIme.app/' || true
rm -rf ~/Library/Input\ Methods/AplIme.app
```

Left out:

- `//mac:mozc_macos`, Mozc's input method application bundle, and anything
  else that needs Qt. The bundle includes the Qt tools from `//gui` (settings,
  dictionary tool, about dialog), so it cannot be built without a Qt
  installation in `src/third_party/qt`.
- The server (`//server:mozc_server_macos`) and `//session:session_test`.
  Their Japanese converter uses C++20 features (parenthesized aggregate
  initialization, lambdas that capture structured bindings) that Apple clang
  14 lacks, so they need Xcode 16, as upstream Mozc says in
  [build_mozc_in_osx.md](build_mozc_in_osx.md), and so macOS 14.5 or later.
  The APL IME's input method app does not use them.

## Windows

Prerequisites, as in [build_mozc_in_windows.md](build_mozc_in_windows.md):
Visual Studio 2022 (or its Build Tools) with the Windows 11 SDK, the x64 C++
tools and ATL; Python 3.12 or later on `PATH`; and `bazelisk` on `PATH`. .NET
is not needed, because the installer is not built.

LLVM (clang-cl) must be in `third_party\llvm`. This fetches it, and MSYS2, but
not Qt, Ninja or the WiX tools:

```bat
python build_tools\update_deps.py --noqt --noninja --nowix
```

If MSYS2 is already installed, add `--nomsys2` and set `BAZEL_SH`, e.g. to
`C:\msys64\usr\bin\bash.exe`. With Python older than 3.14, `update_deps.py`
downloads the large `.tar.xz` LLVM archive and keeps it in
`third_party_cache`; delete that folder afterwards if disk is short.

Then run:

```bat
powershell -ExecutionPolicy Bypass -File build_tools\aplime\check_windows.ps1
```

This builds the APL IME's Windows frontend in `//win32/aplime`: the text
service DLL (`aplime_tip64.dll`), which runs the APL core in-process with no
server and no pipe, the settings program (`aplime_settings.exe`) and a
register tool (`aplime_register.exe`). It runs the APL tests (`//apl/...`)
and the frontend's tests: key translation, the keyboard layout check, reading
keyboard layout DLLs, and the settings file's access list. It also still
builds Mozc's text service (`//win32/tip:mozc_tip64`) and runs its key event
handler test, until that code is deleted. It builds with `-c opt`. Because
`opt` defines `NDEBUG`, `DCHECK`s do not run. It does not use
`--config release_build`, which also strips log messages that tests may
check.

Set `APLIME_BAZEL_STARTUP` for Bazel startup options, and pass build options
as arguments. For example, on a small machine:

```bat
set APLIME_BAZEL_STARTUP=--output_user_root=C:\ab --host_jvm_args=-Xmx2g
powershell -ExecutionPolicy Bypass -File build_tools\aplime\check_windows.ps1 --jobs=4 --local_resources=memory=4096
```

Left out:

*   The installer (`//win32/installer`), because it still bundles the Qt
    settings tool, the server, the broker and the renderer, and needs WiX.
*   The 32-bit DLL (`//win32/aplime:aplime_tip32`, for 32-bit apps) and
    Mozc's ARM64 and 32-bit DLLs, to save time and disk.
*   The server (`//server:mozc_server_win`) and `//session:session_test`:
    the APL IME does not use the Japanese converter.

### Installing for testing

From an elevated prompt, copy `aplime_tip64.dll`, `aplime_settings.exe` and
`aplime_register.exe` from `bazel-out` into one folder under
`C:\Program Files` (the settings program must sit next to the DLL, which
opens it from the taskbar input indicator), then run:

```bat
aplime_register register "C:\Program Files\APL IME\aplime_tip64.dll"
```

This registers the text service under each supported language
(`TsfProfile::GetSupportedLangIds` in `win32/base/tsf_profile.cc`), switched
off, and does not touch anyone's keyboard list, so plain typing keeps the
person's own layout. Then, as the person who will type (not elevated), run:

```bat
"C:\Program Files\APL IME\aplime_settings" --repair
```

This switches the IME on for each language in your keyboard settings; it then
appears in Win+Space under each of them and types plain characters with that
language's keyboard. The settings program's keyboard check offers the same
repair. `aplime_settings --check` prints the check without changing anything.
`Set-WinUserLanguageList` switches the IME off again; run the repair after
it.

`aplime_register unregister` removes the IME. Mozc's own text service uses
the same identifiers, so unregister one before registering the other.
`aplime_register list` prints the session's keyboards and input methods, and
`aplime_register activate 0809` switches the session to the APL IME under a
language, for scripted tests.
