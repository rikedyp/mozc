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
