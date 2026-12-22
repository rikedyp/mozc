# Contributing

Thank you for your interest in contributing to the APL IME.

## Before you start

We read every issue and pull request, and aim to respond within a reasonable
time. If you are planning a substantial change, please open an issue first to
discuss the approach before writing the code.

[How the APL IME works](docs/how_it_works.md) introduces the code, and
[Building the APL IME](docs/build_aplime.md) explains how to build and test it.

## Issues

Search existing issues before opening a new one. When reporting a bug, include:

- The APL IME version, your operating system and, on Linux, your desktop.
- Your keyboard layout and the APL shift key you use.
- The keys you pressed and the application you typed in.
- What you expected to happen and what actually happened.

## Pull requests

- Base your work on the default branch of the repository.
- Keep changes focused. One logical change per pull request.
- Match the existing code style. The code follows the
  [Google style guides](https://google.github.io/styleguide/), and
  `.clang-format` is set up for C++.
- Run the check script for each platform that you can (see
  [Building the APL IME](docs/build_aplime.md)). CI runs all of them.
- Update the documentation and tests where appropriate.
- By submitting a pull request, you agree that your contribution will be
  licensed under the same terms as the repository, the
  [BSD 3-Clause License](LICENSE). There is nothing to sign.

## Copyright lines

CI checks that every source file you add or change has a Dyalog copyright line
in its first 12 lines. A new file starts with:

```
// Copyright <year>, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause
```

Use the file's own comment style. In a file that has a Google copyright line,
keep that line and add `Copyright <year>, Dyalog Ltd.` below it.

The check covers scripts, build files and workflows as well as code. It skips
files that cannot carry such a line, such as Markdown, HTML, JSON and images;
the full list is in `src/build_tools/aplime/check_copyright.py`. To run it on
your commits, from the top of the repository:

```sh
python3 src/build_tools/aplime/check_copyright.py origin/master
```

## Generated and vendored files

If you add generated or vendored paths, add the corresponding
`linguist-generated=true` or `linguist-vendored=true` entries to
`.gitattributes`, so that language statistics and diffs remain accurate.
