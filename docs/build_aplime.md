# Building the APL IME

One command per platform builds the APL IME with Bazel and runs its tests:

| Platform | Command, from `src/` |
|---|---|
| [Linux](#linux) | `build_tools/aplime/check_linux_in_container.sh` |
| [macOS](#macos) | `build_tools/aplime/check_macos.sh` |
| [Windows](#windows) | `powershell -ExecutionPolicy Bypass -File build_tools\aplime\check_windows.ps1` |

Run every command on this page from `src/` unless it says otherwise. The scripts
pass any extra arguments to Bazel, and take Bazel's startup options from
`APLIME_BAZEL_STARTUP`. CI (`.github/workflows/aplime.yaml`) runs the same
checks on every push and pull request.

To make the installers, see [Packaging](packaging.md). To learn how the code
fits together, see [How the APL IME works](how_it_works.md).

## Linux

On an x86-64 machine with podman, nothing else is needed:

```sh
build_tools/aplime/check_linux_in_container.sh
```

This builds the image in `docker/aplime_linux/` (Ubuntu 26.04 with GCC and the
IBus and GTK 3 headers) and runs `build_tools/aplime/check_linux.sh` in it, with
the source tree mounted read-only. Bazel's files are kept in
`~/.cache/aplime-check`; set `APLIME_CACHE` to put them elsewhere.

If your machine has `bazelisk` and the packages listed in the Dockerfile, you
can run the script directly:

```sh
build_tools/aplime/check_linux.sh
```

To build and test only some targets, set `APLIME_TARGETS`:

```sh
APLIME_TARGETS=//apl/... build_tools/aplime/check_linux_in_container.sh
```

### End-to-end test

```sh
unix/ibus/e2e/run_e2e.sh
```

This also needs only podman. It builds the engine, its component file and the
settings dialog, and installs them read-only in a second image
(`unix/ibus/e2e/Dockerfile`, Fedora with IBus). There it starts a private
`ibus-daemon`, sends key events through it, and checks what the engine types.
The cases are in `keys.py`. They cover several settings and one of the engines
for a particular layout.

The test also checks:

- the names, languages and layouts of a few engines, as IBus lists them;
- that the engine offers a "Preferences…" menu item (it does not open it);
- that the engine is the only APL IME process, starts no other, and listens on
  no socket.

### Installing a build

The install paths are compiled into the engine and its component file, so the
files must go exactly where the packages put them. The simplest way to install
your own build is to [make a package](packaging.md#linux-deb-and-rpm) and
install that. For example, from the top of the repository:

```sh
src/build_tools/aplime/package_linux_in_container.sh
sudo apt install ./out/packages/aplime_*.deb    # Debian and Ubuntu
sudo dnf install ./out/packages/aplime-*.rpm    # Fedora
ibus restart
```

Then add an APL input source in the desktop's keyboard settings.

## macOS

You need Xcode (14.3 is enough) and
[bazelisk](https://github.com/bazelbuild/bazelisk) on `PATH`. Bazelisk downloads
the version of Bazel named in `src/.bazeliskrc`.

```sh
build_tools/aplime/check_macos.sh
```

Bazel keeps its files in `~/Library/Caches/bazel`. To put them elsewhere, set
for example `APLIME_BAZEL_STARTUP=--output_user_root=$HOME/aplime-bazel`.

The script builds the application (`//mac:aplime_macos`) and runs most of the
tests with `bazelisk test`. The tests of the input controller and settings
window are an XCTest bundle, which the script builds and then runs with
`xcrun xctest`. Bazel's own runner for these bundles needs a logged-in desktop
session and fails over ssh; `xcrun xctest` works in both.

### Installing a build

The application goes in your own `~/Library/Input Methods`, so no administrator
rights are needed. Run this in Terminal while logged in to the Mac. Over ssh
with nobody logged in, the input source is registered but macOS does not enable
it.

```sh
mkdir -p ~/Library/Input\ Methods
unzip -o "$(bazelisk cquery --config oss_macos --output=files //mac:aplime_macos 2>/dev/null)" \
  -d ~/Library/Input\ Methods
~/Library/Input\ Methods/AplIme.app/Contents/MacOS/AplIme --register
```

The first time, macOS asks whether to enable the input method. Until you accept,
the input source stays disabled and `--select` fails with error -50. Then choose
APL IME in the input menu.

The application manages its own input source:

| Option | What it does |
|---|---|
| `--register` | registers and enables the input source |
| `--select` | does the same, then switches to it |
| `--disable` | disables it |
| `--status` | prints what macOS knows about it |

To remove it:

```sh
~/Library/Input\ Methods/AplIme.app/Contents/MacOS/AplIme --disable
pkill -f 'Input Methods/AplIme.app/' || true
rm -rf ~/Library/Input\ Methods/AplIme.app
```

## Windows

You need:

- Visual Studio 2022, or its Build Tools, with the Windows 11 SDK, the x64 C++
  tools and ATL;
- Python 3.12 or later on `PATH`;
- `bazelisk` on `PATH`.

Fetch LLVM (clang-cl), which must be in `third_party\llvm`, and MSYS2:

```bat
python build_tools\update_deps.py
```

- If MSYS2 is already installed, add `--nomsys2` and set `BAZEL_SH`, for example
  to `C:\msys64\usr\bin\bash.exe`. `--nollvm` skips LLVM.
- With Python older than 3.14, this downloads a larger LLVM archive. Downloads
  are kept in `third_party_cache`, which you can delete afterwards.

Then run:

```bat
powershell -ExecutionPolicy Bypass -File build_tools\aplime\check_windows.ps1
```

This builds the 64-bit text service (`aplime_tip64.dll`), the settings program
(`aplime_settings.exe`) and the register tool (`aplime_register.exe`), and runs
the tests. It leaves out the 32-bit text service
(`//win32/aplime:aplime_tip32`, for 32-bit applications) to save time and disk;
the installer includes it.

The build uses `-c opt`, which turns off `DCHECK`s. It does not use
`--config release_build`, because that also removes log messages that tests may
check.

On a small machine, limit what Bazel uses:

```bat
set APLIME_BAZEL_STARTUP=--output_user_root=C:\ab --host_jvm_args=-Xmx2g
powershell -ExecutionPolicy Bypass -File build_tools\aplime\check_windows.ps1 --jobs=4 --local_resources=memory=4096
```

### Installing a build

The [setup program](packaging.md#windows-setup-program) does all of this. To
install a build by hand:

1. Copy `aplime_tip64.dll`, `aplime_settings.exe` and `aplime_register.exe` from
   `bazel-out` into one folder under `C:\Program Files`. The settings program
   must be next to the DLL, which opens it from the taskbar.
2. From an elevated prompt, register the text service:

   ```bat
   "C:\Program Files\APL IME\aplime_register" register "C:\Program Files\APL IME\aplime_tip64.dll"
   ```

3. As the person who will type, and not elevated, switch it on for the languages
   in your keyboard settings:

   ```bat
   "C:\Program Files\APL IME\aplime_settings" --repair
   ```

Unregister Mozc's text service first if it is installed: it uses the same
identifiers.

The APL IME is then in Win+Space under each of those languages. PowerShell's
`Set-WinUserLanguageList` switches it off again, so repeat step 3 after using
it. [How the APL IME works](how_it_works.md#windows) explains why registering
and switching on are separate.

Other commands, useful in scripts and tests:

| Command | What it does |
|---|---|
| `aplime_settings --check` | prints the keyboard check and changes nothing |
| `aplime_register list` | prints the session's keyboards and input methods |
| `aplime_register activate 0809` | switches the session to the APL IME under a language, here UK English |
| `aplime_register unregister` | removes the text service (needs an elevated prompt) |

`aplime_settings` can write its output to a file with `--out=<file>`.

### Debug log

If the folder `C:\ProgramData\AplImeLog` exists, the text service writes
`tip.log` in it. The log records activation and settings, never keys. To include
sandboxed applications, let ALL APPLICATION PACKAGES write to the folder.
