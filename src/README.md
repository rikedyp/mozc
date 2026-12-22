# src/

The source code of the APL IME. [How the APL IME works](../docs/how_it_works.md)
explains how the parts fit together, and
[Building the APL IME](../docs/build_aplime.md) how to build and test them.

| Directory | Contents |
|---|---|
| [apl/](apl/) | the APL core: key handling, layouts and settings, used by every frontend |
| [win32/](win32/) | the Windows frontend |
| [mac/](mac/) | the macOS frontend |
| [unix/](unix/) | the Linux frontend |
| [data/](data/) | the APL layouts, icons, credits and test data |
| [protocol/](protocol/) | the format of the settings file |
| [base/](base/) | general libraries |
| [testing/](testing/) | libraries for tests |
| [build_tools/](build_tools/) | build utilities; the check and package scripts are in `aplime/` |
| [bazel/](bazel/) | build rules and tools for Bazel |
