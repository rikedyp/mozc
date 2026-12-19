# Building the APL IME

One command per platform builds the APL IME with Bazel and runs its tests,
with the tests of the Mozc base libraries it still uses (`//base/...`,
`//testing/...`). None of them needs Qt.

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
`/usr/share/applications`; the packages ship it. The engine also offers
"Preferences…" in the input source menu.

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
`bazelisk test`. It then builds the XCTest bundle of the app's input
controller and settings window and runs it with `xcrun xctest`. Bazel's own
test runner for XCTest bundles goes through `xcodebuild`, which needs a
logged-in GUI session and fails over ssh; `xcrun xctest` works in both.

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

## Windows

Prerequisites: Visual Studio 2022 (or its Build Tools) with the Windows 11 SDK, the x64 C++
tools and ATL; Python 3.12 or later on `PATH`; and `bazelisk` on `PATH`. The
installer also needs [Inno Setup 7](https://jrsoftware.org/isinfo.php) (see
[Packages](#packages)); .NET and WiX are not needed.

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
keyboard layout DLLs, the settings file's access list, and the text icon
(`//win32/base/...`). It builds with
`-c opt`. Because `opt` defines `NDEBUG`, `DCHECK`s do not run. It does not
use `--config release_build`, which also strips log messages that tests may
check.

Set `APLIME_BAZEL_STARTUP` for Bazel startup options, and pass build options
as arguments. For example, on a small machine:

```bat
set APLIME_BAZEL_STARTUP=--output_user_root=C:\ab --host_jvm_args=-Xmx2g
powershell -ExecutionPolicy Bypass -File build_tools\aplime\check_windows.ps1 --jobs=4 --local_resources=memory=4096
```

Left out: the 32-bit DLL (`//win32/aplime:aplime_tip32`, for 32-bit apps),
to save time and disk.

### Installing for testing

The installer (see [Packages](#packages)) does all of this. To install a
build by hand instead:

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

## Packages

Each platform has a script that builds its installer from a clean build,
with `-c opt`, and puts it in `out/packages` at the top of the repository
(set `APLIME_PACKAGE_DIR` to put it elsewhere). The version comes from
`MAJOR`, `MINOR` and `BUILD_OSS` in `src/version.bzl`
(`build_tools/aplime/aplime_version.py` prints it). CI
(`.github/workflows/aplime_package.yaml`) builds and tests all of them on
every push, and keeps them as workflow artifacts. A tag `v<version>` also
attaches them to a draft GitHub release, which a person checks and
publishes.

Nothing is signed yet. Each script signs when the variables described at its
top are set (Developer ID and notarisation on macOS, Authenticode on
Windows).

### Linux: .deb and .rpm

```sh
build_tools/aplime/package_linux_in_container.sh
build_tools/aplime/test_linux_packages.sh
```

The first script builds `aplime_<version>_<arch>.deb` and
`aplime-<version>-1.<arch>.rpm` for the host's architecture (amd64 or arm64)
in `docker/aplime_linux_package`. That image is Ubuntu 24.04, the oldest
distribution supported, so the binaries need glibc 2.39 or newer: Ubuntu
24.04 and later, Debian 13 (and Raspberry Pi OS based on it), and current
Fedora. The package dependencies come from the binaries (`dpkg-shlibdeps`,
and rpmbuild's sonames), plus `ibus`.

The packages install:

- `/opt/aplime/lib/ibus-engine-aplime` and `/opt/aplime/lib/aplime-setup`
  (the settings dialog), and the engine icon in
  `/opt/aplime/share/ibus-aplime`; these paths are compiled in
  (`config.bzl`);
- `/usr/share/ibus/component/aplime.xml`, the IBus component;
- `/usr/share/applications/ibus-setup-apl-ime.desktop`, for GNOME Settings'
  Preferences button.

There are no install scripts. Installing the component changes IBus's
component directory, so ibus-daemon rebuilds its engine list the next time
it starts: log out and in, or run `ibus restart`. Then add an APL input
source in the desktop's keyboard settings.

The second script installs the packages on Ubuntu 24.04 and 26.04, Debian 13
and Fedora 44 and 45, in containers. On each, it checks that the libraries
the binaries need are there, that a new ibus-daemon lists the APL engines
after install, and that removing the package leaves nothing behind. It then
runs the IBus end-to-end test on the installed `.rpm`.

### macOS: .pkg

```sh
build_tools/aplime/package_macos.sh
```

This builds `aplime-<version>-macos.pkg`. The app is universal (Apple
silicon and Intel), and the package installs it in
`/Library/Input Methods` for every account; that needs an administrator. The
package is not relocatable, so Installer always puts the app there, even if
a copy is in `~/Library/Input Methods`. Remove such copies first: two
copies with one bundle ID confuse the input menu.

Before installing, the package stops a running AplIme, so that apps get the
new one the next time they use it. Afterwards, it registers the input
source for the person logged in at the screen (`AplIme --register`, run in
their session). The first time, macOS asks them to allow the input method.
Other accounts add it in System Settings › Keyboard › Input Sources.

Signing: `APLIME_MAC_APP_IDENTITY` signs the app with the hardened runtime,
`APLIME_MAC_INSTALLER_IDENTITY` signs the package, and
`APLIME_MAC_NOTARY_PROFILE` (a `notarytool store-credentials` profile)
notarises and staples it. Without them, the app keeps Bazel's ad-hoc
signature. That runs on the Mac that built it, but macOS blocks the input
method when the package is downloaded from the internet.

To uninstall, run as an administrator:

```sh
sudo pkill -x AplIme
sudo rm -rf "/Library/Input Methods/AplIme.app"
sudo pkgutil --forget com.dyalog.inputmethod.AplIme
```

### Windows: setup program

```bat
powershell -ExecutionPolicy Bypass -File build_tools\aplime\package_windows.ps1
```

This builds `aplime-<version>-windows-x64-setup.exe` with
[Inno Setup 7](https://jrsoftware.org/isinfo.php), from
`win32\installer\aplime.iss`. It needs everything `check_windows.ps1`
needs, plus Inno Setup 7: `ISCC.exe` on `PATH`, in `APLIME_ISCC`, or in
`C:\Program Files\Inno Setup 7`. It builds the 32-bit text service DLL as
well as the 64-bit one, so 32-bit apps get the IME too.

The setup program needs administrator rights, because the text service is
registered for the whole machine. It:

1. installs the DLLs, `aplime_settings.exe` and `aplime_register.exe` in
   `C:\Program Files\APL IME`, and adds "APL IME Settings" to the Start
   menu;
2. runs `aplime_register register` with both DLLs (see
   [Installing for testing](#installing-for-testing));
3. on a fresh install, runs `aplime_settings --repair` as the person
   installing, which switches the IME on for their languages, and adds an
   Active Setup entry that runs it once for each other person when they
   next sign in. Upgrades leave everyone's choice alone. A deployment tool
   that runs the setup program as SYSTEM reaches people at their next
   sign-in only.

An upgrade renames the DLLs that running apps have loaded (Windows allows
this) and deletes them at the next restart. Apps keep the old IME until
they restart, and the upgrade never asks to close apps or restart Windows.
Uninstalling (Settings › Apps) unregisters the text service.

For managed deployment, the setup program takes Inno Setup's usual switches,
e.g. `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG=<file>`; the uninstaller,
`C:\Program Files\APL IME\unins000.exe`, takes the same.

Signing: set `APLIME_WIN_SIGN_ARGS` to the `signtool sign` arguments, e.g.
`/fd sha256 /tr <timestamp URL> /td sha256 /sha1 <certificate thumbprint>`.
The script then signs the DLLs and programs, the setup program and its
uninstaller.

`build_tools\aplime\test_windows_package.ps1 <setup.exe>`, run as an
administrator on a machine without the APL IME, installs silently, upgrades
over the top, then uninstalls. At each step it checks the files, both COM
registrations, the TSF profile, the Active Setup entry and the Start menu
entry.
