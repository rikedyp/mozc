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

The script runs the APL core tests with `bazelisk test` and builds the
InputMethodKit frontend (`//mac:mozc_macos_main_lib`). It then builds the
frontend's XCTest bundles and runs them with `xcrun xctest`. Bazel's own test
runner for those bundles goes through `xcodebuild`, which needs a logged-in
GUI session and fails over ssh; `xcrun xctest` works in both.

Left out:

- `//mac:mozc_macos`, the input method application bundle, and anything else
  that needs Qt. The bundle includes the Qt tools from `//gui` (settings,
  dictionary tool, about dialog), so it cannot be built without a Qt
  installation in `src/third_party/qt`.
- The server (`//server:mozc_server_macos`) and `//session:session_test`.
  Their Japanese converter uses C++20 features (parenthesized aggregate
  initialization, lambdas that capture structured bindings) that Apple clang
  14 lacks, so they need Xcode 16, as upstream Mozc says in
  [build_mozc_in_osx.md](build_mozc_in_osx.md), and so macOS 14.5 or later.
  The APL IME's macOS frontend does not use them.
