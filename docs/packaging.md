# Packaging

Each platform has a script that builds its installer and puts it in
`out/packages` at the top of the repository. Set `APLIME_PACKAGE_DIR` to put it
elsewhere. Run the commands from `src/`.

| Platform | Installer | Script in `build_tools/aplime/` |
|---|---|---|
| [Linux](#linux-deb-and-rpm) | `aplime_<version>_<arch>.deb`, `aplime-<version>-1.<arch>.rpm` | `package_linux_in_container.sh` |
| [macOS](#macos-pkg) | `aplime-<version>-macos.pkg` | `package_macos.sh` |
| [Windows](#windows-setup-program) | `aplime-<version>-windows-x64-setup.exe` | `package_windows.ps1` |

The builds use `-c opt`. As with the [check scripts](build_aplime.md), extra
arguments go to Bazel, and `APLIME_BAZEL_STARTUP` holds its startup options.

## Versions, CI and releases

The version comes from `MAJOR`, `MINOR` and `BUILD_OSS` in `src/version.bzl`.
`build_tools/aplime/aplime_version.py` prints it.

CI (`.github/workflows/aplime_package.yaml`) builds and tests all the installers
on every push and pull request, and keeps them as workflow artifacts. Pushing a
tag `v<version>` also attaches them to a draft GitHub release, which a person
checks and publishes.

## Signing

CI does not sign the installers. The macOS and Windows scripts sign when these
variables are set:

| Variable | Use |
|---|---|
| `APLIME_MAC_APP_IDENTITY` | "Developer ID Application" identity: signs the application, with the hardened runtime |
| `APLIME_MAC_INSTALLER_IDENTITY` | "Developer ID Installer" identity: signs the package |
| `APLIME_MAC_NOTARY_PROFILE` | profile made with `notarytool store-credentials`: notarises the package and staples the ticket; the package must be signed |
| `APLIME_WIN_SIGN_ARGS` | arguments for `signtool sign`: signs the DLLs, the programs, the setup program and its uninstaller |

For Windows, `signtool.exe` must be on `PATH`. The arguments are, for example,
`/fd sha256 /tr <timestamp URL> /td sha256 /sha1 <certificate thumbprint>`.

Without an identity, the Mac application has only an ad-hoc signature. It runs
on the Mac that built it, but macOS blocks the input method if the package was
downloaded from the internet.

## Linux: .deb and .rpm

```sh
build_tools/aplime/package_linux_in_container.sh
build_tools/aplime/test_linux_packages.sh
```

Both need podman or docker. The first builds a `.deb` and an `.rpm` for the
machine's own architecture, x86-64 or ARM64, in the image in
`docker/aplime_linux_package`. That image is Ubuntu 24.04, the oldest
distribution supported, so the programs need glibc 2.39 or later: Ubuntu 24.04
and later, Debian 13 (and Raspberry Pi OS based on it), and current Fedora.

The packages depend on `ibus` and on the libraries that the programs use, which
`dpkg-shlibdeps` and `rpmbuild` work out. They install:

| Path | What it is |
|---|---|
| `/opt/aplime/lib/ibus-engine-aplime` | the engine |
| `/opt/aplime/lib/aplime-setup` | the settings dialog |
| `/opt/aplime/share/ibus-aplime/` | the engine's icon |
| `/usr/share/ibus/component/aplime.xml` | the component file, which tells IBus about the engine |
| `/usr/share/applications/ibus-setup-apl-ime.desktop` | opens the settings from GNOME's Preferences button |
| `/usr/share/doc/aplime/` | the licence and credits |

The paths under `/opt/aplime` are compiled in, from `config.bzl`.

There are no install scripts. IBus finds the new engines when it next starts, so
log out and in, or run `ibus restart`.

The second script installs the packages in containers of Ubuntu 24.04 and 26.04,
Debian 13, and Fedora 44 and 45. On each it checks that the libraries are there,
that IBus lists the APL engines, and that removing the package leaves nothing
behind. It then runs the [end-to-end test](build_aplime.md#end-to-end-test) on
the installed `.rpm`. Set `APLIME_TEST_IMAGES` to test other images.

## macOS: .pkg

```sh
build_tools/aplime/package_macos.sh
```

This needs what [`check_macos.sh`](build_aplime.md#macos) needs. The application
runs on Apple silicon and Intel, and needs macOS 12 or later.

The package installs `AplIme.app` in `/Library/Input Methods`, for every account
on the Mac, so it needs an administrator. It always installs there, even if
there is a copy in `~/Library/Input Methods`. Remove such copies first: two
copies with one bundle identifier confuse the input menu.

- Before installing, the package stops a running AplIme, so that applications
  get the new one when they next use it.
- Afterwards, it registers the input source for the person who is logged in at
  the screen. The first time, macOS asks them to allow it. Other accounts add it
  in System Settings › Keyboard › Input Sources.

To uninstall, as an administrator:

```sh
sudo pkill -x AplIme
sudo rm -rf "/Library/Input Methods/AplIme.app"
sudo pkgutil --forget com.dyalog.inputmethod.AplIme
```

## Windows: setup program

```bat
powershell -ExecutionPolicy Bypass -File build_tools\aplime\package_windows.ps1
```

This needs what [`check_windows.ps1`](build_aplime.md#windows) needs, and
[Inno Setup 7](https://jrsoftware.org/isinfo.php). The script looks for
`ISCC.exe` in `APLIME_ISCC`, on `PATH`, and in Inno Setup's default folder. The
installer itself is described by `win32\installer\aplime.iss`. It includes the
32-bit text service as well as the 64-bit one, and runs on Windows 11 on x64.

The setup program needs administrator rights, because a text service is
registered for the whole machine. It:

1. installs the DLLs, `aplime_settings.exe` and `aplime_register.exe` in
   `C:\Program Files\APL IME`, and adds "APL IME Settings" to the Start menu;
2. runs `aplime_register register` with both DLLs;
3. on a fresh install only, runs `aplime_settings --repair` for the person
   installing, which switches the APL IME on for their languages. It also adds an
   Active Setup entry, which does the same for everyone else when they next sign
   in.

An upgrade leaves each person's choice alone. It renames the DLLs that running
applications have loaded, and Windows deletes them at the next restart. It never
asks to close applications or restart Windows; applications use the old version
until they are restarted.

Uninstalling (Settings › Apps) unregisters the text service and removes the
files.

### Managed deployment

The setup program takes Inno Setup's usual switches, for example
`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG=<file>`. So does the uninstaller,
`C:\Program Files\APL IME\unins000.exe`. If the setup program runs as SYSTEM,
people get the APL IME when they next sign in.

### Testing the setup program

On a machine without the APL IME, from an elevated prompt:

```bat
powershell -ExecutionPolicy Bypass -File build_tools\aplime\test_windows_package.ps1 <setup.exe>
```

This installs, upgrades over the top, and uninstalls, all silently. After each
install it checks the files, the registration of both DLLs, the TSF profile, the
Active Setup entry and the Start menu entry; after uninstalling, it checks that
they are gone.
